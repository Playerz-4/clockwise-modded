//! Talks to the running Clockwise (src/httpd.h) on a worker thread, so the window never waits for it.
use eframe::egui;
use serde_json::Value;
use std::io::{Read, Write};
use std::net::{SocketAddr, TcpStream};
use std::sync::mpsc::{self, Receiver, RecvTimeoutError, Sender};
use std::time::{Duration, Instant};

pub struct Link {
    tx: Sender<String>,
    rx: Receiver<(String, Result<Value, String>)>,
}

impl Link {
    /// `url` is what the app hands us: http://127.0.0.1:PORT/?t=TOKEN
    pub fn start(url: &str, ctx: egui::Context) -> Option<Link> {
        let rest = url.strip_prefix("http://127.0.0.1:")?;
        let (port, token) = rest.split_once("/?t=")?;
        let port: u16 = port.parse().ok()?;
        let token = token.to_owned();
        let (tx, req_rx) = mpsc::channel::<String>();
        let (rep_tx, rx) = mpsc::channel();
        std::thread::spawn(move || {
            let mut heard = Instant::now();
            loop {
                let req = match req_rx.recv_timeout(Duration::from_millis(700)) {
                    Ok(r) => r,
                    Err(RecvTimeoutError::Timeout) => "state".to_owned(),
                    Err(RecvTimeoutError::Disconnected) => return,
                };
                let answer = post(port, &token, &req);
                match &answer {
                    Ok(_) => heard = Instant::now(),
                    // Clockwise has quit: this window has nothing left to show
                    Err(_) if heard.elapsed() > Duration::from_secs(5) => std::process::exit(0),
                    Err(_) => {}
                }
                if rep_tx.send((req, answer)).is_err() {
                    return;
                }
                ctx.request_repaint();
            }
        });
        Some(Link { tx, rx })
    }

    pub fn send(&self, req: impl Into<String>) {
        let _ = self.tx.send(req.into());
    }

    pub fn next(&self) -> Option<(String, Result<Value, String>)> {
        self.rx.try_recv().ok()
    }
}

fn post(port: u16, token: &str, body: &str) -> Result<Value, String> {
    let io = |e: std::io::Error| e.to_string();
    let addr = SocketAddr::from(([127, 0, 0, 1], port));
    let mut s = TcpStream::connect_timeout(&addr, Duration::from_secs(2)).map_err(io)?;
    s.set_read_timeout(Some(Duration::from_secs(8))).map_err(io)?;
    s.set_write_timeout(Some(Duration::from_secs(8))).map_err(io)?;
    let head = format!(
        "POST /call?t={token} HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\nContent-Length: {}\r\nConnection: close\r\n\r\n",
        body.len()
    );
    s.write_all(head.as_bytes()).map_err(io)?;
    s.write_all(body.as_bytes()).map_err(io)?;
    let mut all = Vec::new();
    s.read_to_end(&mut all).map_err(io)?;
    let at = all.windows(4).position(|w| w == b"\r\n\r\n").ok_or("no answer")?;
    if !all.starts_with(b"HTTP/1.1 200") {
        return Err("refused".into());
    }
    serde_json::from_slice(&all[at + 4..]).map_err(|e| e.to_string())
}
