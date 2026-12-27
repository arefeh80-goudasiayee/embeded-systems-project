(() => {
  if (location.origin !== "https://wokwi.com" ||
      location.pathname !== "/projects/484381917539429377") return;
  let lastSent = "";
  let busy = false;
  async function forward() {
    const serial = document.querySelector('#simple-tabpanel-0');
    if (!serial) return;
    const text = serial.textContent;
    const start = text.lastIndexOf("VITAL_JSON:");
    if (start < 0) { lastSent = ""; return; }
    const match = text.slice(start, start + 1024).match(/^VITAL_JSON:\s*(\{[^\r\n]*\})/);
    if (!match) return;
    const line = match[1];
    if (busy || line === lastSent) return;
    let reading;
    try { reading = JSON.parse(line); } catch {
      try { reading = JSON.parse(line.replace(/\\"/g, '"')); } catch { return; }
    }
    busy = true;
    try {
      const result = await chrome.runtime.sendMessage({type: "vital-reading", reading});
      if (result?.ok) lastSent = line;
    } catch { /* The local service may not be running yet. */ }
    finally { busy = false; }
  }
  setInterval(forward, 500);
  forward();
})();
