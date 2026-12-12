use anyhow::Result;
use candle_core::{DType, Device, Module, Tensor, D};
use candle_nn::{embedding, linear_no_bias, ops, rms_norm, Embedding, Linear, RmsNorm, VarBuilder};
use serde::Deserialize;
use std::path::Path;

#[derive(Debug, Deserialize, Clone)]
pub struct RopeScaling {
    pub factor: f64,
    pub low_freq_factor: f64,
    pub high_freq_factor: f64,
    pub original_max_position_embeddings: f64,
}

#[derive(Debug, Deserialize, Clone)]
pub struct Config {
    pub vocab_size: usize,
    pub hidden_size: usize,
    pub intermediate_size: usize,
    pub num_hidden_layers: usize,
    pub num_attention_heads: usize,
    pub num_key_value_heads: usize,
    pub head_dim: Option<usize>,
    pub rms_norm_eps: f64,
    pub rope_theta: f64,
    pub rope_scaling: Option<RopeScaling>,
}

impl Config {
    pub fn head_dim(&self) -> usize {
        self.head_dim.unwrap_or(self.hidden_size / self.num_attention_heads)
    }
}

fn llama3_inv_freq(cfg: &Config) -> Vec<f64> {
    let hd = cfg.head_dim();
    let base: Vec<f64> = (0..hd / 2)
        .map(|i| 1.0 / cfg.rope_theta.powf((2 * i) as f64 / hd as f64))
        .collect();
    let Some(rs) = &cfg.rope_scaling else { return base };
    let low_wavelen = rs.original_max_position_embeddings / rs.low_freq_factor;
    let high_wavelen = rs.original_max_position_embeddings / rs.high_freq_factor;
    base.into_iter()
        .map(|inv| {
            let wavelen = 2.0 * std::f64::consts::PI / inv;
            if wavelen > low_wavelen {
                inv / rs.factor
            } else if wavelen < high_wavelen {
                inv
            } else {
                let smooth = (rs.original_max_position_embeddings / wavelen - rs.low_freq_factor)
                    / (rs.high_freq_factor - rs.low_freq_factor);
                (1.0 - smooth) * inv / rs.factor + smooth * inv
            }
        })
        .collect()
}

struct Layer {
    q: Linear,
    k: Linear,
    v: Linear,
    o: Linear,
    gate: Linear,
    up: Linear,
    down: Linear,
    ln_attn: RmsNorm,
    ln_mlp: RmsNorm,
    n_heads: usize,
    n_kv: usize,
    head_dim: usize,
}

fn apply_rope(x: &Tensor, cos: &Tensor, sin: &Tensor) -> Result<Tensor> {
    let half = x.dim(D::Minus1)? / 2;
    let x1 = x.narrow(D::Minus1, 0, half)?;
    let x2 = x.narrow(D::Minus1, half, half)?;
    let cos = cos.reshape((1, 1, cos.dim(0)?, half))?;
    let sin = sin.reshape((1, 1, sin.dim(0)?, half))?;
    let r1 = (x1.broadcast_mul(&cos)? - x2.broadcast_mul(&sin)?)?;
    let r2 = (x2.broadcast_mul(&cos)? + x1.broadcast_mul(&sin)?)?;
    Ok(Tensor::cat(&[&r1, &r2], D::Minus1)?)
}

fn repeat_kv(x: &Tensor, n_rep: usize) -> Result<Tensor> {
    if n_rep == 1 {
        return Ok(x.clone());
    }
    let (b, n_kv, t, d) = x.dims4()?;
    Ok(x.unsqueeze(2)?
        .expand((b, n_kv, n_rep, t, d))?
        .reshape((b, n_kv * n_rep, t, d))?)
}

impl Layer {
    fn load(cfg: &Config, vb: VarBuilder) -> Result<Self> {
        let h = cfg.hidden_size;
        let hd = cfg.head_dim();
        let attn = vb.pp("self_attn");
        let mlp = vb.pp("mlp");
        Ok(Self {
            q: linear_no_bias(h, cfg.num_attention_heads * hd, attn.pp("q_proj"))?,
            k: linear_no_bias(h, cfg.num_key_value_heads * hd, attn.pp("k_proj"))?,
            v: linear_no_bias(h, cfg.num_key_value_heads * hd, attn.pp("v_proj"))?,
            o: linear_no_bias(cfg.num_attention_heads * hd, h, attn.pp("o_proj"))?,
            gate: linear_no_bias(h, cfg.intermediate_size, mlp.pp("gate_proj"))?,
            up: linear_no_bias(h, cfg.intermediate_size, mlp.pp("up_proj"))?,
            down: linear_no_bias(cfg.intermediate_size, h, mlp.pp("down_proj"))?,
            ln_attn: rms_norm(h, cfg.rms_norm_eps, vb.pp("input_layernorm"))?,
            ln_mlp: rms_norm(h, cfg.rms_norm_eps, vb.pp("post_attention_layernorm"))?,
            n_heads: cfg.num_attention_heads,
            n_kv: cfg.num_key_value_heads,
            head_dim: hd,
        })
    }

    fn forward(&self, x: &Tensor, cos: &Tensor, sin: &Tensor) -> Result<Tensor> {
        let (b, t, _) = x.dims3()?;
        let h = self.ln_attn.forward(x)?;
        let q = self.q.forward(&h)?.reshape((b, t, self.n_heads, self.head_dim))?.transpose(1, 2)?;
        let k = self.k.forward(&h)?.reshape((b, t, self.n_kv, self.head_dim))?.transpose(1, 2)?;
        let v = self.v.forward(&h)?.reshape((b, t, self.n_kv, self.head_dim))?.transpose(1, 2)?;
        let q = apply_rope(&q.contiguous()?, cos, sin)?;
        let k = apply_rope(&k.contiguous()?, cos, sin)?;
        let rep = self.n_heads / self.n_kv;
        let k = repeat_kv(&k, rep)?.contiguous()?;
        let v = repeat_kv(&v.contiguous()?, rep)?.contiguous()?;

        let scale = 1.0 / (self.head_dim as f64).sqrt();
        let scores = (q.matmul(&k.transpose(2, 3)?)? * scale)?;
        let probs = ops::softmax_last_dim(&scores)?;
        let ctx = probs.matmul(&v)?.transpose(1, 2)?.contiguous()?.reshape((b, t, self.n_heads * self.head_dim))?;
        let x = (x + self.o.forward(&ctx)?)?;

        let h = self.ln_mlp.forward(&x)?;
        let act = (ops::silu(&self.gate.forward(&h)?)? * self.up.forward(&h)?)?;
        Ok((x + self.down.forward(&act)?)?)
    }
}

pub struct BidirectionalLlama {
    embed: Embedding,
    layers: Vec<Layer>,
    norm: RmsNorm,
    inv_freq: Vec<f64>,
    device: Device,
}

impl BidirectionalLlama {
    pub fn load(dir: &Path, device: &Device) -> Result<(Self, Config)> {
        let cfg: Config = serde_json::from_slice(&std::fs::read(dir.join("config.json"))?)?;
        let weights = dir.join("model.safetensors");
        let vb = unsafe { VarBuilder::from_mmaped_safetensors(&[weights], DType::F32, device)? };
        let embed = embedding(cfg.vocab_size, cfg.hidden_size, vb.pp("embed_tokens"))?;
        let layers = (0..cfg.num_hidden_layers)
            .map(|i| Layer::load(&cfg, vb.pp(format!("layers.{i}"))))
            .collect::<Result<Vec<_>>>()?;
        let norm = rms_norm(cfg.hidden_size, cfg.rms_norm_eps, vb.pp("norm"))?;
        let inv_freq = llama3_inv_freq(&cfg);
        Ok((Self { embed, layers, norm, inv_freq, device: device.clone() }, cfg))
    }

    pub fn forward(&self, ids: &Tensor) -> Result<Tensor> {
        let t = ids.dim(1)?;
        let half = self.inv_freq.len();
        let mut cos = Vec::with_capacity(t * half);
        let mut sin = Vec::with_capacity(t * half);
        for pos in 0..t {
            for f in &self.inv_freq {
                let a = pos as f64 * f;
                cos.push(a.cos() as f32);
                sin.push(a.sin() as f32);
            }
        }
        let cos = Tensor::from_vec(cos, (t, half), &self.device)?;
        let sin = Tensor::from_vec(sin, (t, half), &self.device)?;
        let mut x = self.embed.forward(ids)?;
        for layer in &self.layers {
            x = layer.forward(&x, &cos, &sin)?;
        }
        Ok(self.norm.forward(&x)?)
    }
}
