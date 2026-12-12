use std::collections::HashMap;
use std::path::Path;

pub struct Rules {
    pub hitap: String,
    pub topic_only: bool,
    pub command_prefix: String,
    pub offtopic_reply: String,
    pub unknown_reply: String,
    pub unsure_command_reply: String,
}

fn capitalize(s: &str) -> String {
    let mut c = s.chars();
    match c.next() {
        Some(f) => f.to_uppercase().collect::<String>() + c.as_str(),
        None => String::new(),
    }
}

fn soften(text: &str) -> String {
    let mut chars = text.chars();
    match (chars.next(), chars.next()) {
        (Some(a), Some(b)) if a.is_uppercase() && b.is_lowercase() => a.to_lowercase().collect::<String>() + &text[a.len_utf8()..],
        _ => text.to_string(),
    }
}

impl Rules {
    pub fn load(path: &Path) -> Self {
        let raw = std::fs::read_to_string(path).unwrap_or_default();
        let kv: HashMap<String, String> = raw
            .lines()
            .filter_map(|l| {
                let (k, v) = l.split_once('=')?;
                let k = k.trim();
                (!k.is_empty() && !k.contains(' ') && !k.starts_with('#')).then(|| (k.to_string(), v.trim().to_string()))
            })
            .collect();
        let get = |k: &str, d: &str| kv.get(k).cloned().unwrap_or_else(|| d.to_string());
        Self {
            hitap: get("hitap", "azizim"),
            topic_only: get("konu_siniri", "acik") != "kapali",
            command_prefix: get("komut_kabul_oneki", "Tamamdır"),
            offtopic_reply: get("konu_disi_cevap", "Ben yalnızca su altı ROV sistemimiz hakkında konuşabilirim."),
            unknown_reply: get("anlasilmadi_cevap", "Seni tam anlayamadım."),
            unsure_command_reply: get("komut_emin_degil_cevap", "Komuttan emin olamadım, uygulamıyorum."),
        }
    }

    pub fn address(&self, text: &str) -> String {
        if text.to_lowercase().contains(&self.hitap.to_lowercase()) {
            return text.to_string();
        }
        format!("{}, {}", capitalize(&self.hitap), soften(text))
    }

    pub fn accepted(&self, detail: &str) -> String {
        format!("{} {}, {}", self.command_prefix, self.hitap, detail)
    }
}
