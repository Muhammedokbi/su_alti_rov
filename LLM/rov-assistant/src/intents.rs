use crate::embedder::{cosine, Embedder};
use anyhow::Result;
use serde::{Deserialize, Serialize};
use std::path::Path;

#[derive(Debug, Deserialize, Serialize, Clone)]
pub struct Intent {
    pub name: String,
    pub kind: String,
    #[serde(default)]
    pub action: Option<String>,
    #[serde(default)]
    pub reply: Option<String>,
    pub examples: Vec<String>,
}

#[derive(Debug, Deserialize, Serialize)]
pub struct IntentFile {
    pub intents: Vec<Intent>,
}

#[derive(Serialize, Deserialize)]
struct Cache {
    hash: u64,
    vectors: Vec<Vec<Vec<f32>>>,
}

pub struct IntentIndex {
    pub intents: Vec<Intent>,
    vectors: Vec<Vec<Vec<f32>>>,
    query_prompt: String,
}

#[derive(Debug, Clone)]
pub struct Match {
    pub intent: Intent,
    pub score: f32,
    pub runner_up: Option<(String, f32)>,
}

fn fnv(bytes: &[u8], seed: u64) -> u64 {
    bytes.iter().fold(seed ^ 0xcbf29ce484222325, |h, b| (h ^ *b as u64).wrapping_mul(0x100000001b3))
}

impl IntentIndex {
    pub fn load(embedder: &Embedder, intents_path: &Path, cache_path: &Path, query_prompt_name: &str, doc_prompt_name: &str) -> Result<Self> {
        let raw = std::fs::read(intents_path)?;
        let file: IntentFile = serde_json::from_slice(&raw)?;
        let tag = format!("{}|{}|{}", embedder.model_dir.display(), query_prompt_name, doc_prompt_name);
        let hash = fnv(tag.as_bytes(), fnv(&raw, 0));

        if let Ok(bytes) = std::fs::read(cache_path) {
            if let Ok(cache) = serde_json::from_slice::<Cache>(&bytes) {
                if cache.hash == hash {
                    return Ok(Self { intents: file.intents, vectors: cache.vectors, query_prompt: embedder.prompt(query_prompt_name) });
                }
            }
        }

        let doc_prompt = embedder.prompt(doc_prompt_name);
        let mut vectors = Vec::new();
        for intent in &file.intents {
            let mut v = Vec::new();
            for ex in &intent.examples {
                v.push(embedder.encode(&doc_prompt, ex)?);
            }
            vectors.push(v);
        }
        if let Some(parent) = cache_path.parent() {
            std::fs::create_dir_all(parent)?;
        }
        std::fs::write(cache_path, serde_json::to_vec(&Cache { hash, vectors: vectors.clone() })?)?;
        Ok(Self { intents: file.intents, vectors, query_prompt: embedder.prompt(query_prompt_name) })
    }

    pub fn classify(&self, embedder: &Embedder, text: &str) -> Result<Match> {
        let q = embedder.encode(&self.query_prompt, text)?;
        let mut scored: Vec<(usize, f32)> = self
            .vectors
            .iter()
            .enumerate()
            .map(|(i, exs)| {
                let mut sims: Vec<f32> = exs.iter().map(|v| cosine(&q, v)).collect();
                sims.sort_by(|a, b| b.partial_cmp(a).unwrap());
                let top = sims.iter().take(2).sum::<f32>() / sims.len().min(2).max(1) as f32;
                (i, top)
            })
            .collect();
        scored.sort_by(|a, b| b.1.partial_cmp(&a.1).unwrap());
        let (best, score) = scored[0];
        let runner_up = scored.get(1).map(|(i, s)| (self.intents[*i].name.clone(), *s));
        Ok(Match { intent: self.intents[best].clone(), score, runner_up })
    }
}

pub fn add_example(intents_path: &Path, intent: &str, phrase: &str) -> Result<bool> {
    let mut file: IntentFile = serde_json::from_slice(&std::fs::read(intents_path)?)?;
    let Some(target) = file.intents.iter_mut().find(|i| i.name == intent) else { return Ok(false) };
    if !target.examples.iter().any(|e| e == phrase) {
        target.examples.push(phrase.to_string());
    }
    std::fs::write(intents_path, serde_json::to_string_pretty(&file)?)?;
    Ok(true)
}
