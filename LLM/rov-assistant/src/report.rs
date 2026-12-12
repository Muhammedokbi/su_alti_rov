use serde_json::Value;
use std::collections::VecDeque;
use std::time::{SystemTime, UNIX_EPOCH};

pub fn now_ms() -> i64 {
    SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_millis() as i64).unwrap_or(0)
}

fn at<'a>(v: &'a Value, path: &str) -> Option<&'a Value> {
    path.split('.').try_fold(v, |cur, key| cur.get(key)).filter(|x| !x.is_null())
}

fn num(v: &Value, path: &str) -> Option<f64> {
    at(v, path).and_then(Value::as_f64)
}

fn flag(v: &Value, path: &str) -> bool {
    at(v, path).and_then(Value::as_bool).unwrap_or(false)
}

pub fn telemetry_age_s(t: &Value) -> Option<f64> {
    num(t, "ts_ms").map(|ts| (now_ms() as f64 - ts) / 1000.0)
}

pub fn is_fresh(t: &Value) -> bool {
    telemetry_age_s(t).map(|a| a < 3.0).unwrap_or(false)
}

struct Sample {
    t: f64,
    roll: f64,
    pitch: f64,
    yaw: f64,
}

#[derive(Default)]
pub struct ImuHistory {
    samples: VecDeque<Sample>,
}

impl ImuHistory {
    pub fn push(&mut self, t: &Value) {
        if !flag(t, "ana.attitude.valid") {
            return;
        }
        let (Some(ts), Some(roll), Some(pitch), Some(yaw)) = (
            num(t, "ts_ms"),
            num(t, "ana.attitude.roll_deg"),
            num(t, "ana.attitude.pitch_deg"),
            num(t, "ana.attitude.yaw_deg"),
        ) else {
            return;
        };
        let ts = ts / 1000.0;
        if self.samples.back().map(|s| (s.t - ts).abs() < 0.05).unwrap_or(false) {
            return;
        }
        self.samples.push_back(Sample { t: ts, roll, pitch, yaw });
        while self.samples.front().map(|s| ts - s.t > 15.0).unwrap_or(false) {
            self.samples.pop_front();
        }
    }

    fn std(values: impl Iterator<Item = f64>) -> f64 {
        let v: Vec<f64> = values.collect();
        if v.len() < 2 {
            return 0.0;
        }
        let mean = v.iter().sum::<f64>() / v.len() as f64;
        (v.iter().map(|x| (x - mean).powi(2)).sum::<f64>() / v.len() as f64).sqrt()
    }

    fn yaw_rate(&self) -> Option<f64> {
        if self.samples.len() < 2 {
            return None;
        }
        let mut total = 0.0;
        let mut prev = self.samples.front()?.yaw;
        for s in self.samples.iter().skip(1) {
            let mut d = s.yaw - prev;
            while d > 180.0 { d -= 360.0; }
            while d < -180.0 { d += 360.0; }
            total += d;
            prev = s.yaw;
        }
        let dt = self.samples.back()?.t - self.samples.front()?.t;
        (dt > 1.0).then(|| total / dt)
    }

    fn span_s(&self) -> f64 {
        match (self.samples.front(), self.samples.back()) {
            (Some(a), Some(b)) => b.t - a.t,
            _ => 0.0,
        }
    }
}

fn tilt_word(deg: f64) -> &'static str {
    let a = deg.abs();
    if a < 5.0 { "dengede" } else if a < 15.0 { "hafif eğik" } else if a < 30.0 { "belirgin eğik" } else { "tehlikeli derecede eğik" }
}

pub fn imu(t: &Value, h: &ImuHistory) -> String {
    if !flag(t, "ana.attitude.valid") {
        return "IMU verisi gelmiyor; Ana ROV'a bağlı olmayabilirim veya BNO055 yanıt vermiyor.".into();
    }
    let roll = num(t, "ana.attitude.roll_deg").unwrap_or(0.0);
    let pitch = num(t, "ana.attitude.pitch_deg").unwrap_or(0.0);
    let yaw = num(t, "ana.attitude.yaw_deg").unwrap_or(0.0);
    let mut s = format!(
        "Roll {:.1}° ({}), pitch {:.1}° ({}), yön {:.0}°.",
        roll, tilt_word(roll), pitch, tilt_word(pitch), yaw
    );
    if h.span_s() >= 4.0 {
        let osc = ImuHistory::std(h.samples.iter().map(|x| x.roll)).max(ImuHistory::std(h.samples.iter().map(|x| x.pitch)));
        let osc_word = if osc > 3.0 { "belirgin salınım var" } else if osc > 1.2 { "hafif salınım var" } else { "sakin, salınım yok" };
        s += &format!(" Son {:.0} sn: {} (sapma {:.1}°).", h.span_s(), osc_word, osc);
        if let Some(r) = h.yaw_rate() {
            if r.abs() > 10.0 {
                s += &format!(" Dönüyor: {:.0}°/sn.", r);
            } else {
                s += " Yön sabit.";
            }
        }
    }
    s += if flag(t, "ana.stabilize") { " IMU dengelemesi AÇIK." } else { " IMU dengelemesi kapalı." };
    s
}

pub fn depth(t: &Value) -> String {
    match num(t, "ana.depth_m") {
        None => "Derinlik verisi gelmiyor (basınç sensörü yanıt vermiyor olabilir).".into(),
        Some(d) => {
            let v = num(t, "ana.vertical_speed_ms").unwrap_or(0.0);
            let dir = if v > 0.05 { "batıyor" } else if v < -0.05 { "yükseliyor" } else { "derinliği sabit" };
            let mut s = format!("Derinlik {:.2} m, dikey hız {:.2} m/sn ({}).", d, v, dir);
            if flag(t, "ana.autonomous") {
                if let Some(target) = num(t, "ana.depth_target_m") {
                    s += &format!(" Otonom mod hedefi {:.2} m.", target);
                }
            }
            s
        }
    }
}

pub fn battery(t: &Value) -> String {
    match (num(t, "ana.battery.volts"), num(t, "ana.battery.percent")) {
        (Some(v), Some(p)) => {
            let note = if p <= 20.0 { " Kritik seviye, şarj gerekli!" } else if p <= 35.0 { " Azalıyor, dikkat." } else { "" };
            format!("Pil {:.2} V, yaklaşık %{:.0}.{}", v, p, note)
        }
        _ => "Pil verisi gelmiyor (GPIO34 bölücüsü okunamıyor olabilir).".into(),
    }
}

pub fn torpedo(t: &Value) -> String {
    let rem = num(t, "ana.torpedo.remaining").unwrap_or(3.0) as i64;
    let fired: Vec<String> = at(t, "ana.torpedo.fired")
        .and_then(Value::as_array)
        .map(|a| a.iter().enumerate().filter(|(_, v)| v.as_bool().unwrap_or(false)).map(|(i, _)| (i + 1).to_string()).collect())
        .unwrap_or_default();
    let mut s = format!("{} torpido kaldı.", rem);
    if !fired.is_empty() {
        s += &format!(" Ateşlenenler: {}.", fired.join(", "));
    }
    s += if flag(t, "ana.armed") { " ROV ARMED." } else { " ROV ARMED değil (ateşleme için ARM gerekir)." };
    if flag(t, "ana.torpedo.sequence_running") {
        s += " Sıralı atış sürüyor.";
    }
    s
}

pub fn camera(t: &Value) -> String {
    if !flag(t, "ana.camera.connected") {
        return "Ana ROV kamerası bağlı değil.".into();
    }
    let fps = num(t, "ana.camera.fps").unwrap_or(0.0);
    let w = num(t, "ana.camera.width").unwrap_or(0.0);
    let h = num(t, "ana.camera.height").unwrap_or(0.0);
    let mut s = format!("Kamera bağlı: {:.0} FPS, {:.0}x{:.0}", fps, w, h);
    if let Some(p) = num(t, "ana.camera.ping_ms") {
        s += &format!(", ağ gecikmesi {:.0} ms", p);
    }
    s += ".";
    if let Some(b) = num(t, "ana.camera.brightness") {
        let word = if b < 25.0 { "çok karanlık" } else if b < 70.0 { "loş" } else if b < 180.0 { "normal" } else { "çok parlak" };
        s += &format!(" Görüntü {} (parlaklık {:.0}/255).", word, b);
    }
    if let Some(sh) = num(t, "ana.camera.sharpness") {
        let word = if sh < 1.5 { "neredeyse düz/bulanık (sudan dolayı ya da lens kirli olabilir)" } else if sh < 4.0 { "düşük detaylı" } else { "detaylı" };
        s += &format!(" Netlik: {}.", word);
    }
    s += " Not: Görüntünün içeriğini (nesne, hedef) yorumlayamam; bu model yalnızca metin gömme modeli, bir görüntü modeli değil. Yalnızca parlaklık/netlik ölçümlerini aktarırım.";
    s
}

pub fn problems(t: &Value) -> String {
    let mut items: Vec<String> = Vec::new();
    match telemetry_age_s(t) {
        None => return "Uygulamadan hiç veri gelmedi; ROV arayüzü çalışmıyor ya da LLM köprüsü kapalı.".into(),
        Some(a) if a >= 3.0 => items.push(format!("Uygulamadan {:.0} sn'dir veri gelmiyor (arayüz kapanmış veya köprü kapalı olabilir).", a)),
        _ => {}
    }
    if let Some(w) = at(t, "warnings").and_then(Value::as_array) {
        for x in w {
            let level = x.get("level").and_then(Value::as_str).unwrap_or("warn");
            let text = x.get("text").and_then(Value::as_str).unwrap_or("");
            items.push(format!("{}{}", if level == "crit" { "KRİTİK: " } else { "" }, text));
        }
    }
    if let Some(log) = at(t, "recent_log").and_then(Value::as_array) {
        let bad: Vec<&str> = log
            .iter()
            .filter_map(Value::as_str)
            .filter(|l| ["ERR", "Koptu", "Hatası", "hata", "başarısız", "Kamera bağlı değil"].iter().any(|k| l.contains(k)))
            .collect();
        for l in bad.iter().rev().take(3).rev() {
            items.push(format!("Günlükte: {}", l));
        }
    }
    if items.is_empty() {
        "Şu an tespit ettiğim bir sorun yok.".into()
    } else {
        format!("{} sorun/uyarı var:\n- {}", items.len(), items.join("\n- "))
    }
}

pub fn status(t: &Value, h: &ImuHistory) -> String {
    if !is_fresh(t) {
        return problems(t);
    }
    let mode = if flag(t, "ana.autonomous") { "otonom" } else { "manuel" };
    let armed = if flag(t, "ana.armed") { "ARMED" } else { "DISARMED" };
    let link = if flag(t, "ana.link.connected") { "bağlı" } else { "bağlı değil" };
    format!(
        "Ana ROV {}, {}, {} mod.\n{}\n{}\n{}\n{}\n{}",
        link, armed, mode, imu(t, h), depth(t), battery(t), camera(t).split(" Not:").next().unwrap_or(""), torpedo(t)
    )
}

pub fn help() -> String {
    "Şunları yapabilirim: genel durum, IMU/denge, kamera, pil, derinlik, torpido durumu ve sorun raporu verebilirim. \
     Komut olarak: torpidoları sırayla ateşle, N. torpidoyu ateşle, ARM/DISARM, otonom/manuel, IMU dengeleme aç/kapa, acil dur. \
     Fiziksel komutlar için Arayüz > LLM sayfasından izin verilmesi gerekir; acil durdurma ve DISARM her zaman çalışır.".into()
}
