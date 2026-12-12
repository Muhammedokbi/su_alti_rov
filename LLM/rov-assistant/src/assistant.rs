use crate::bridge::Bridge;
use crate::embedder::Embedder;
use crate::intents::IntentIndex;
use crate::report::{self, ImuHistory};
use crate::rules::Rules;
use crate::search::{self, Search};
use regex::Regex;
use serde_json::{json, Value};
use std::path::PathBuf;
use std::time::Duration;

pub const REPORT_MIN: f32 = 0.0;
pub const COMMAND_MIN: f32 = 0.0;
const CHAT_MIN: f32 = 0.6;

pub struct Assistant {
    pub embedder: Embedder,
    pub index: IntentIndex,
    pub bridge: Bridge,
    pub rules_path: PathBuf,
    pub history: ImuHistory,
    pub search: Search,
    pub send_commands: bool,
    pub report_min: f32,
    pub command_min: f32,
}

pub struct Reply {
    pub text: String,
    pub intent: String,
    pub score: f32,
}

fn parse_torpedo_index(text: &str) -> Option<u8> {
    let t = text.to_lowercase();
    let words: [(&str, u8); 9] = [
        ("birinci", 1), ("ikinci", 2), ("üçüncü", 3), ("1.", 1), ("2.", 2), ("3.", 3), ("bir numaralı", 1), ("iki numaralı", 2), ("üç numaralı", 3),
    ];
    for (w, n) in words {
        if t.contains(w) {
            return Some(n);
        }
    }
    let re = Regex::new(r"(?:torpido\s*|numaral[ıi]\s*|^|\s)([1-3])(?:\D|$)").ok()?;
    re.captures(&t).and_then(|c| c[1].parse().ok())
}

fn wants_sequence(text: &str) -> bool {
    let t = text.to_lowercase();
    ["sırayla", "sıra ile", "sırasıyla", "art arda", "peş peşe", "hepsini", "tümünü", "bütün", "tüm torpido", "tamamını"]
        .iter()
        .any(|k| t.contains(k))
}

fn looks_like_question(text: &str) -> bool {
    let t = text.to_lowercase();
    ["kaç", "kac", "kadar", "nedir", "neden", "niye", "hangi", "nerede", "nasıl", "nasil", "ne zaman", "süre", "sure ", "saniye"]
        .iter()
        .any(|k| t.contains(k))
}

fn looks_like_doc_question(text: &str) -> bool {
    let t = text.to_lowercase();
    ["pin", "gpio", "kod", "dosya", "firmware", "fonksiyon", "tanımlı", "tanimli", "adres", "port", "protokol", "kütüphane", "kutuphane", "bağlantı", "baglanti", "kablo", "nasıl çalış", "nasil calis", "nerede"]
        .iter()
        .any(|k| t.contains(k))
}

impl Assistant {
    pub fn handle(&mut self, text: &str) -> Reply {
        let rules = Rules::load(&self.rules_path);
        let telemetry = self.bridge.read_json("telemetry.json").unwrap_or(Value::Null);
        self.history.push(&telemetry);

        let m = match self.index.classify(&self.embedder, text) {
            Ok(m) => m,
            Err(e) => {
                return Reply { text: rules.address(&format!("İç hata: {e}")), intent: "error".into(), score: 0.0 };
            }
        };
        let mut intent = m.intent.clone();
        let mut score = m.score;
        let is_command = intent.kind == "command";
        let min = if is_command { self.command_min } else { self.report_min };

        if is_command && intent.name == "fire_torpedo" && wants_sequence(text) {
            if let Some(seq) = self.index.intents.iter().find(|i| i.name == "fire_torpedo_sequence") {
                intent = seq.clone();
            }
        }

        let doc_hint = looks_like_doc_question(text);
        let asks = looks_like_question(text);
        let weak_chat = intent.kind == "chat" && score < CHAT_MIN;
        if intent.kind == "search" || score < min || weak_chat || (doc_hint && !is_command) || (asks && is_command) {
            return self.answer_from_files(&rules, text, score);
        }

        if is_command {
            if let Some((other, other_score)) = &m.runner_up {
                let other_is_command = self.index.intents.iter().any(|i| &i.name == other && i.kind == "command");
                let same_family = other.starts_with("fire_torpedo") && intent.name.starts_with("fire_torpedo");
                if other_is_command && !same_family && score - other_score < 0.05 {
                    return Reply { text: rules.address(&rules.unsure_command_reply), intent: "unsure".into(), score };
                }
            }
        }

        let name = intent.name.clone();
        let body = match intent.kind.as_str() {
            "chat" => intent.reply.clone().unwrap_or_default(),
            "report" => match name.as_str() {
                "status_report" => report::status(&telemetry, &self.history),
                "imu_report" => report::imu(&telemetry, &self.history),
                "camera_report" => report::camera(&telemetry),
                "battery_report" => report::battery(&telemetry),
                "depth_report" => report::depth(&telemetry),
                "torpedo_report" => report::torpedo(&telemetry),
                "problems_report" => report::problems(&telemetry),
                _ => report::help(),
            },
            _ => return self.run_command(&rules, &intent.action.clone().unwrap_or_default(), &name, text, score),
        };
        Reply { text: rules.address(&body), intent: name, score }
    }

    fn answer_from_files(&mut self, rules: &Rules, text: &str, score: f32) -> Reply {
        let hits = match self.search.query(&self.embedder, text, 2) {
            Ok(h) => h,
            Err(e) => return Reply { text: rules.address(&format!("Arama sırasında hata: {e}")), intent: "search".into(), score },
        };
        if hits.is_empty() {
            return Reply { text: rules.address(&rules.unknown_reply), intent: "none".into(), score };
        }
        Reply { text: rules.address(&search::format_hits(&hits)), intent: "search".into(), score }
    }

    fn run_command(&mut self, rules: &Rules, action: &str, name: &str, text: &str, score: f32) -> Reply {
        let mut params = json!({});
        if action == "fire_torpedo" {
            match parse_torpedo_index(text) {
                Some(n) => params = json!({"index": n}),
                None => {
                    return Reply { text: rules.address("Hangi torpidoyu ateşleyeyim? 1, 2 veya 3 numarasını söyle ya da \"sırayla ateşle\" de."), intent: name.into(), score };
                }
            }
        }
        if !self.send_commands {
            return Reply {
                text: rules.address(&format!("[kuru çalıştırma] gönderilecek komut: {action} {params}")),
                intent: name.into(),
                score,
            };
        }
        let id = match self.bridge.send_command(action, params) {
            Ok(id) => id,
            Err(e) => return Reply { text: rules.address(&format!("Komut yazılamadı: {e}")), intent: name.into(), score },
        };
        let text = match self.bridge.wait_result(&id, Duration::from_secs(4)) {
            Some((true, msg)) => rules.accepted(&lowercase_first(&msg)),
            Some((false, msg)) => rules.address(&format!("Yapamadım: {msg}")),
            None => rules.address("Komutu gönderdim ama uygulamadan yanıt gelmedi; ROV arayüzü açık mı?"),
        };
        Reply { text, intent: name.into(), score }
    }
}

fn lowercase_first(s: &str) -> String {
    let mut c = s.chars();
    match (c.next(), c.next()) {
        (Some(a), Some(b)) if a.is_uppercase() && b.is_lowercase() => a.to_lowercase().collect::<String>() + &s[a.len_utf8()..],
        _ => s.to_string(),
    }
}
