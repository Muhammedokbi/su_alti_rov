use crate::report::now_ms;
use anyhow::Result;
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::time::{Duration, Instant};

pub struct Bridge {
    pub dir: PathBuf,
}

impl Bridge {
    pub fn new(dir: &Path) -> Result<Self> {
        std::fs::create_dir_all(dir)?;
        Ok(Self { dir: dir.to_path_buf() })
    }

    fn write_atomic(&self, name: &str, bytes: &[u8]) -> Result<()> {
        let tmp = self.dir.join(format!(".{name}.tmp"));
        std::fs::write(&tmp, bytes)?;
        std::fs::rename(&tmp, self.dir.join(name))?;
        Ok(())
    }

    pub fn read_json(&self, name: &str) -> Option<Value> {
        let bytes = std::fs::read(self.dir.join(name)).ok()?;
        serde_json::from_slice(&bytes).ok()
    }

    pub fn heartbeat(&self, backend: &str, state: &str) -> Result<()> {
        self.write_atomic("assistant_status.json", json!({"ts_ms": now_ms(), "backend": backend, "state": state}).to_string().as_bytes())
    }

    pub fn reply(&self, id: &str, text: &str, intent: &str, score: f32) -> Result<()> {
        let v = json!({"id": id, "text": text, "intent": intent, "score": score, "ts_ms": now_ms()});
        self.write_atomic("outbox.json", v.to_string().as_bytes())
    }

    pub fn send_command(&self, action: &str, params: Value) -> Result<String> {
        let id = format!("llm-{}", now_ms());
        let v = json!({"id": id, "action": action, "params": params, "ts_ms": now_ms(), "source": "rov-assistant"});
        self.write_atomic("command.json", v.to_string().as_bytes())?;
        Ok(id)
    }

    pub fn wait_result(&self, id: &str, timeout: Duration) -> Option<(bool, String)> {
        let start = Instant::now();
        while start.elapsed() < timeout {
            if let Some(v) = self.read_json("command_result.json") {
                if v.get("id").and_then(Value::as_str) == Some(id) {
                    let ok = v.get("ok").and_then(Value::as_bool).unwrap_or(false);
                    let msg = v.get("message").and_then(Value::as_str).unwrap_or("").to_string();
                    return Some((ok, msg));
                }
            }
            std::thread::sleep(Duration::from_millis(100));
        }
        None
    }
}
