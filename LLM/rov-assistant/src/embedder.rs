use crate::model::BidirectionalLlama;
use anyhow::{anyhow, Result};
use candle_core::{Device, Tensor};
use serde::Deserialize;
use std::path::{Path, PathBuf};
use tokenizers::Tokenizer;

#[derive(Deserialize)]
struct SbertConfig {
    prompts: std::collections::HashMap<String, String>,
}

pub struct Embedder {
    model: BidirectionalLlama,
    tokenizer: Tokenizer,
    device: Device,
    prompts: std::collections::HashMap<String, String>,
    pub model_dir: PathBuf,
}

impl Embedder {
    pub fn load(dir: &Path) -> Result<Self> {
        let device = Device::Cpu;
        let (model, _cfg) = BidirectionalLlama::load(dir, &device)?;
        let tokenizer = Tokenizer::from_file(dir.join("tokenizer.json")).map_err(|e| anyhow!("tokenizer: {e}"))?;
        let sb: SbertConfig = serde_json::from_slice(&std::fs::read(dir.join("config_sentence_transformers.json"))?)?;
        Ok(Self { model, tokenizer, device, prompts: sb.prompts, model_dir: dir.to_path_buf() })
    }

    pub fn prompt(&self, name: &str) -> String {
        self.prompts.get(name).cloned().unwrap_or_default()
    }

    pub fn encode(&self, prompt: &str, text: &str) -> Result<Vec<f32>> {
        let enc = self
            .tokenizer
            .encode(format!("{prompt}{text}"), true)
            .map_err(|e| anyhow!("tokenize: {e}"))?;
        let ids: Vec<u32> = enc.get_ids().to_vec();
        let n = ids.len();
        let ids = Tensor::from_vec(ids, (1, n), &self.device)?;
        let hidden = self.model.forward(&ids)?;
        let pooled = hidden.mean(1)?;
        let norm = pooled.sqr()?.sum_keepdim(1)?.sqrt()?;
        let unit = pooled.broadcast_div(&norm)?;
        Ok(unit.squeeze(0)?.to_vec1::<f32>()?)
    }
}

pub fn cosine(a: &[f32], b: &[f32]) -> f32 {
    a.iter().zip(b).map(|(x, y)| x * y).sum()
}
