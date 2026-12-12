mod assistant;
mod bridge;
mod embedder;
mod intents;
mod model;
mod report;
mod rules;
mod search;

use anyhow::{anyhow, Result};
use assistant::Assistant;
use bridge::Bridge;
use embedder::Embedder;
use intents::IntentIndex;
use report::ImuHistory;
use search::Search;
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Arc;
use std::time::Duration;

const BACKEND: &str = "bilge-embedding-1b (rust/candle)";
const DEFAULT_REPORT_MIN: f32 = 0.45;
const DEFAULT_COMMAND_MIN: f32 = 0.55;

struct Paths {
    llm: PathBuf,
    model: PathBuf,
    runtime: PathBuf,
}

fn find_llm_dir(explicit: Option<String>) -> Result<PathBuf> {
    if let Some(p) = explicit.or_else(|| std::env::var("ROV_LLM_DIR").ok()) {
        return Ok(PathBuf::from(p));
    }
    let mut cur = std::env::current_exe()?.parent().map(Path::to_path_buf);
    while let Some(dir) = cur {
        if dir.join("intents.json").exists() {
            return Ok(dir);
        }
        cur = dir.parent().map(Path::to_path_buf);
    }
    let cwd = std::env::current_dir()?;
    for cand in [cwd.clone(), cwd.join(".."), cwd.join("LLM")] {
        if cand.join("intents.json").exists() {
            return Ok(cand);
        }
    }
    Err(anyhow!("LLM klasörü bulunamadı (--llm-dir ile ver)"))
}

struct Args {
    cmd: String,
    rest: Vec<String>,
    llm_dir: Option<String>,
    send: bool,
    report_min: f32,
    command_min: f32,
}

fn parse_args() -> Args {
    let mut it = std::env::args().skip(1);
    let cmd = it.next().unwrap_or_else(|| "help".into());
    let mut a = Args { cmd, rest: vec![], llm_dir: None, send: false, report_min: DEFAULT_REPORT_MIN, command_min: DEFAULT_COMMAND_MIN };
    while let Some(x) = it.next() {
        match x.as_str() {
            "--llm-dir" => a.llm_dir = it.next(),
            "--send" => a.send = true,
            "--min" => a.report_min = it.next().and_then(|v| v.parse().ok()).unwrap_or(a.report_min),
            "--cmd-min" => a.command_min = it.next().and_then(|v| v.parse().ok()).unwrap_or(a.command_min),
            _ => a.rest.push(x),
        }
    }
    a
}

fn paths(a: &Args) -> Result<Paths> {
    let llm = find_llm_dir(a.llm_dir.clone())?;
    let model = llm.join("BilgeTübitak/Bilge-embedding-1B/Bilge-embedding-1B");
    let runtime = llm.join("runtime");
    Ok(Paths { llm, model, runtime })
}

fn build(a: &Args, p: &Paths, send: bool) -> Result<Assistant> {
    let embedder = Embedder::load(&p.model)?;
    let index = IntentIndex::load(&embedder, &p.llm.join("intents.json"), &p.runtime.join("intent_cache.json"), "query", "document")?;
    Ok(Assistant {
        embedder,
        index,
        bridge: Bridge::new(&p.runtime)?,
        rules_path: p.llm.join("KURALLAR.md"),
        history: ImuHistory::default(),
        search: Search::new(p.llm.parent().map(Path::to_path_buf).unwrap_or_else(|| p.llm.clone())),
        send_commands: send,
        report_min: a.report_min,
        command_min: a.command_min,
    })
}

fn serve(a: &Args) -> Result<()> {
    let p = paths(a)?;
    let bridge = Bridge::new(&p.runtime)?;
    let ready = Arc::new(AtomicBool::new(false));
    {
        let ready = ready.clone();
        let hb = Bridge::new(&p.runtime)?;
        std::thread::spawn(move || loop {
            let state = if ready.load(Ordering::Relaxed) { "ready" } else { "loading" };
            let _ = hb.heartbeat(BACKEND, state);
            std::thread::sleep(Duration::from_secs(2));
        });
    }
    eprintln!("[asistan] model yükleniyor: {}", p.model.display());
    let mut asst = build(a, &p, true)?;
    ready.store(true, Ordering::Relaxed);
    eprintln!("[asistan] hazır, inbox.json bekleniyor ({})", p.runtime.display());

    let mut last_id = bridge.read_json("inbox.json").and_then(|v| v.get("id").and_then(Value::as_str).map(String::from)).unwrap_or_default();
    let mut tick = 0u32;
    loop {
        std::thread::sleep(Duration::from_millis(250));
        tick += 1;
        if tick % 2 == 0 {
            if let Some(t) = bridge.read_json("telemetry.json") {
                asst.history.push(&t);
            }
        }
        let Some(msg) = bridge.read_json("inbox.json") else { continue };
        let id = msg.get("id").and_then(Value::as_str).unwrap_or("").to_string();
        if id.is_empty() || id == last_id {
            continue;
        }
        last_id = id.clone();
        let text = msg.get("text").and_then(Value::as_str).unwrap_or("").trim().to_string();
        if text.is_empty() {
            continue;
        }
        let r = asst.handle(&text);
        eprintln!("[asistan] «{}» → {} ({:.2})", text, r.intent, r.score);
        bridge.reply(&id, &r.text, &r.intent, r.score)?;
    }
}

fn read_phrase(a: &Args, skip: usize) -> String {
    a.rest.iter().skip(skip).cloned().collect::<Vec<_>>().join(" ")
}

fn main() -> Result<()> {
    let a = parse_args();
    match a.cmd.as_str() {
        "serve" => serve(&a),
        "say" => {
            let p = paths(&a)?;
            let mut asst = build(&a, &p, a.send)?;
            let r = asst.handle(&read_phrase(&a, 0));
            println!("{}\n[niyet: {} skor: {:.3}]", r.text, r.intent, r.score);
            Ok(())
        }
        "embed" => {
            let p = paths(&a)?;
            let e = Embedder::load(&p.model)?;
            let kind = a.rest.first().cloned().unwrap_or_else(|| "document".into());
            let v = e.encode(&e.prompt(&kind), &read_phrase(&a, 1))?;
            println!("{}", json!(v));
            Ok(())
        }
        "teach" => {
            let p = paths(&a)?;
            let intent = a.rest.first().cloned().ok_or_else(|| anyhow!("kullanım: teach <niyet> <cümle>"))?;
            let phrase = read_phrase(&a, 1);
            if intents::add_example(&p.llm.join("intents.json"), &intent, &phrase)? {
                println!("eklendi: [{intent}] {phrase}");
            } else {
                println!("böyle bir niyet yok: {intent}");
            }
            Ok(())
        }
        "eval" => {
            let p = paths(&a)?;
            let asst = build(&a, &p, false)?;
            let file = a.rest.first().cloned().ok_or_else(|| anyhow!("kullanım: eval <dosya.tsv>"))?;
            let (mut ok, mut total) = (0, 0);
            for line in std::fs::read_to_string(file)?.lines() {
                let Some((want, phrase)) = line.split_once('\t') else { continue };
                let m = asst.index.classify(&asst.embedder, phrase)?;
                let hit = m.intent.name == want || (want == "none" && m.score < a.report_min);
                total += 1;
                ok += hit as i32;
                let ru = m.runner_up.map(|(n, s)| format!("{n} {s:.2}")).unwrap_or_default();
                println!("{} {:<22} -> {:<22} {:.3} (2.: {}) | {}", if hit { "OK " } else { "XX " }, want, m.intent.name, m.score, ru, phrase);
            }
            println!("doğru: {ok}/{total}");
            Ok(())
        }
        _ => {
            println!("rov-assistant serve | say [--send] <metin> | embed <query|document> <metin> | teach <niyet> <cümle> | eval <tsv>");
            Ok(())
        }
    }
}
