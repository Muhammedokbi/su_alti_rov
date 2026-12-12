use crate::embedder::{cosine, Embedder};
use anyhow::Result;
use std::collections::{HashMap, HashSet};
use std::path::{Path, PathBuf};

const SKIP_DIRS: &[&str] = &[".git", "build", "target", "runtime", "trained", "BilgeTübitak", "LLM", "node_modules", "__pycache__", "venv", "env", "site-packages", "dist", "out"];
const EXTS: &[&str] = &["ino", "cpp", "hpp", "h", "md", "txt", "py", "cmake", "rs"];
const SKIP_FILES: &[&str] = &["camera_index.h"];
const MAX_FILE_BYTES: u64 = 400_000;
const WINDOW: usize = 6;
const STRIDE: usize = 3;
const CANDIDATES: usize = 8;
const MAX_LINE_CHARS: usize = 150;

const STOP: &[&str] = &[
    "ne", "nedir", "neler", "nere", "nerede", "hangi", "bana", "soyle", "soyler", "soylermisin", "misin", "mi", "mu", "mı", "bir", "ve", "ile", "icin",
    "bu", "nasil", "var", "falan", "sen", "ben", "su", "alti", "alt", "rov", "sistem", "lutfen", "bak", "bakar", "bul", "goster", "ara", "arastir",
    "anlat", "acikla", "azizim", "gibi", "kadar", "ama", "de", "da", "ki", "evet", "hayir", "biraz", "bilgi", "ver", "verir", "yap", "olan", "olarak",
    "bagli", "bagl", "sunu", "onu", "hepsi", "hep", "cok", "daha", "en", "her",
];

const SUFFIXES: &[&str] = &[
    "lerinin", "larinin", "lerin", "larin", "leri", "lari", "ler", "lar", "nin", "nun", "den", "dan", "ten", "tan", "ini", "unu", "si", "ni", "nu", "in",
    "un", "le", "la", "yi", "yu", "de", "da", "te", "ta", "i",
];

pub struct Hit {
    pub path: String,
    pub start: usize,
    pub lines: Vec<String>,
}

struct Chunk {
    path: String,
    start: usize,
    lines: Vec<String>,
    stems: Vec<String>,
}

pub struct Search {
    root: PathBuf,
    cache: HashMap<u64, Vec<f32>>,
}

fn fold(c: char) -> char {
    match c {
        'ç' | 'Ç' => 'c',
        'ğ' | 'Ğ' => 'g',
        'ı' | 'İ' => 'i',
        'ö' | 'Ö' => 'o',
        'ş' | 'Ş' => 's',
        'ü' | 'Ü' => 'u',
        _ => c,
    }
}

fn stem(token: &str) -> String {
    let mut t = token.to_string();
    for _ in 0..2 {
        if let Some(s) = SUFFIXES.iter().find(|s| t.ends_with(**s) && t.len() >= s.len() + 3) {
            t.truncate(t.len() - s.len());
        }
    }
    if t.len() > 3 && t.ends_with('s') {
        t.pop();
    }
    t.chars().take(6).collect()
}

fn tokens(text: &str) -> Vec<String> {
    let mut spaced = String::with_capacity(text.len() + 8);
    let mut prev_lower = false;
    for c in text.chars() {
        if c.is_uppercase() && prev_lower {
            spaced.push(' ');
        }
        prev_lower = c.is_lowercase() || c.is_ascii_digit();
        spaced.push(fold(c).to_ascii_lowercase());
    }
    spaced
        .split(|c: char| !c.is_ascii_alphanumeric())
        .filter(|t| t.len() >= 2 && !STOP.contains(t))
        .map(stem)
        .filter(|t| !STOP.contains(&t.as_str()) && t.len() >= 2)
        .collect()
}

fn is_definition(line: &str) -> bool {
    let t = line.trim_start();
    t.starts_with("#define") || ((t.starts_with("const ") || t.starts_with("static const") || t.starts_with("constexpr")) && t.contains('='))
}

fn fnv(s: &str) -> u64 {
    s.bytes().fold(0xcbf29ce484222325u64, |h, b| (h ^ b as u64).wrapping_mul(0x100000001b3))
}

fn collect_files(dir: &Path, out: &mut Vec<PathBuf>) {
    let Ok(rd) = std::fs::read_dir(dir) else { return };
    let mut entries: Vec<_> = rd.flatten().collect();
    entries.sort_by_key(|e| e.file_name());
    for e in entries {
        let p = e.path();
        let name = e.file_name().to_string_lossy().to_string();
        if p.is_dir() {
            if !name.starts_with('.') && !SKIP_DIRS.contains(&name.as_str()) {
                collect_files(&p, out);
            }
        } else if !SKIP_FILES.contains(&name.as_str()) {
            let ext = p.extension().and_then(|x| x.to_str()).unwrap_or("");
            let ok = EXTS.contains(&ext) || name == "CMakeLists.txt";
            if ok && std::fs::metadata(&p).map(|m| m.len() <= MAX_FILE_BYTES).unwrap_or(false) {
                out.push(p);
            }
        }
    }
}

fn load_chunks(root: &Path) -> Vec<Chunk> {
    let mut files = Vec::new();
    collect_files(root, &mut files);
    let mut chunks = Vec::new();
    for f in files {
        let Ok(bytes) = std::fs::read(&f) else { continue };
        let text = String::from_utf8_lossy(&bytes).to_string();
        let rel = f.strip_prefix(root).unwrap_or(&f).to_string_lossy().to_string();
        let lines: Vec<String> = text.lines().map(|l| l.trim_end().to_string()).collect();
        let name_stems = tokens(&rel);
        let mut i = 0;
        while i < lines.len() {
            let end = (i + WINDOW).min(lines.len());
            let slice: Vec<String> = lines[i..end].to_vec();
            if slice.iter().any(|l| !l.trim().is_empty()) {
                let mut stems: Vec<String> = slice.iter().flat_map(|l| tokens(l)).collect();
                stems.extend(name_stems.iter().cloned());
                chunks.push(Chunk { path: rel.clone(), start: i + 1, lines: slice, stems });
            }
            if end == lines.len() {
                break;
            }
            i += STRIDE;
        }
    }
    chunks
}

impl Search {
    pub fn new(root: PathBuf) -> Self {
        Self { root, cache: HashMap::new() }
    }

    pub fn query(&mut self, embedder: &Embedder, text: &str, want: usize) -> Result<Vec<Hit>> {
        let q: Vec<String> = {
            let mut seen = HashSet::new();
            tokens(text).into_iter().filter(|t| seen.insert(t.clone())).collect()
        };
        if q.is_empty() {
            return Ok(vec![]);
        }
        let chunks = load_chunks(&self.root);
        if chunks.is_empty() {
            return Ok(vec![]);
        }
        let n = chunks.len() as f32;
        let avg = chunks.iter().map(|c| c.stems.len()).sum::<usize>() as f32 / n;
        let mut df: HashMap<&str, f32> = HashMap::new();
        for term in &q {
            let d = chunks.iter().filter(|c| c.stems.iter().any(|s| s == term)).count() as f32;
            df.insert(term.as_str(), d);
        }
        let mut scored: Vec<(usize, f32)> = chunks
            .iter()
            .enumerate()
            .map(|(i, c)| {
                let len = c.stems.len() as f32;
                let mut s = 0.0;
                let mut matched = 0;
                for term in &q {
                    let d = df[term.as_str()];
                    if d == 0.0 {
                        continue;
                    }
                    let tf = c.stems.iter().filter(|x| *x == term).count() as f32;
                    if tf == 0.0 {
                        continue;
                    }
                    let idf = (1.0 + (n - d + 0.5) / (d + 0.5)).ln();
                    s += idf * tf * 2.2 / (tf + 1.2 * (0.25 + 0.75 * len / avg));
                    matched += 1;
                }
                let coverage = matched as f32 / q.len() as f32;
                if matched * 2 < q.len() {
                    return (i, 0.0);
                }
                s *= coverage * coverage;
                if s > 0.0 && c.lines.iter().any(|l| is_definition(l)) {
                    s *= 1.6;
                }
                (i, s)
            })
            .filter(|(_, s)| *s > 0.0)
            .collect();
        scored.sort_by(|a, b| b.1.partial_cmp(&a.1).unwrap());
        scored.truncate(CANDIDATES);
        if scored.is_empty() {
            return Ok(vec![]);
        }
        let lex_max = scored[0].1;
        let qvec = embedder.encode(&embedder.prompt("query"), text)?;
        let doc_prompt = embedder.prompt("document");
        let mut sims = Vec::with_capacity(scored.len());
        for (i, _) in &scored {
            let c = &chunks[*i];
            let body = c.lines.join("\n");
            let key = fnv(&format!("{}:{}", c.path, body));
            if !self.cache.contains_key(&key) {
                let compact = body.split_whitespace().collect::<Vec<_>>().join(" ");
                let clipped: String = compact.chars().take(700).collect();
                let v = embedder.encode(&doc_prompt, &format!("{}\n{}", c.path, clipped))?;
                self.cache.insert(key, v);
            }
            sims.push(cosine(&qvec, &self.cache[&key]));
        }
        let (lo, hi) = sims.iter().fold((f32::MAX, f32::MIN), |(l, h), s| (l.min(*s), h.max(*s)));
        let mut final_scores: Vec<(usize, f32)> = scored
            .iter()
            .zip(&sims)
            .map(|((i, lex), sim)| (*i, 0.6 * lex / lex_max + 0.4 * (sim - lo) / (hi - lo + 1e-6)))
            .collect();
        final_scores.sort_by(|a, b| b.1.partial_cmp(&a.1).unwrap());

        let mut hits: Vec<Hit> = Vec::new();
        for (i, _) in final_scores {
            let c = &chunks[i];
            let overlaps = hits.iter().any(|h| h.path == c.path && c.start < h.start + WINDOW && h.start < c.start + WINDOW);
            if overlaps {
                continue;
            }
            hits.push(Hit { path: c.path.clone(), start: c.start, lines: c.lines.clone() });
            if hits.len() >= want {
                break;
            }
        }
        Ok(hits)
    }
}

pub fn format_hits(hits: &[Hit]) -> String {
    let mut out = String::from("Dosyaları taradım, en alakalı yerler şunlar:");
    for (k, h) in hits.iter().enumerate() {
        out.push_str(&format!("\n\n{}) {}  (satır {}-{})", k + 1, h.path, h.start, h.start + h.lines.len() - 1));
        for (j, l) in h.lines.iter().enumerate() {
            if l.trim().is_empty() {
                continue;
            }
            let shown: String = l.chars().take(MAX_LINE_CHARS).collect();
            out.push_str(&format!("\n  {:>4}  {}", h.start + j, shown));
        }
    }
    out
}
