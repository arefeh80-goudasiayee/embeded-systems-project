const projectPath = "/projects/484381917539429377";
chrome.runtime.onMessage.addListener((message, sender, respond) => {
  let url;
  try { url = new URL(sender.url); } catch { return false; }
  if (sender.id !== chrome.runtime.id || url.origin !== "https://wokwi.com" ||
      url.pathname !== projectPath || message?.type !== "vital-reading") return false;
  const r = message.reading;
  const tabId = sender.tab?.id;
  if (!r || ![r.temperature_c, r.heart_rate, r.spo2_percent, r.respiration_bpm].every(Number.isFinite) ||
      !["NORMAL", "WARNING", "CRITICAL", "SENSOR_ERROR"].includes(r.status)) return false;
  fetch("http://127.0.0.1:8001/ingest", {
    method: "POST", cache: "no-store", redirect: "error", credentials: "omit",
    headers: {"Content-Type": "application/json", "X-Device-Key": "wokwi-demo-p001"},
    body: JSON.stringify({temperature_c: r.temperature_c, heart_rate: r.heart_rate,
      spo2_percent: r.spo2_percent, respiration_bpm: r.respiration_bpm, status: r.status})
  }).then(response => {
    if (tabId != null) chrome.action.setBadgeText({tabId, text: response.ok ? "OK" : "!"});
    respond({ok: response.ok});
  }).catch(() => {
    if (tabId != null) chrome.action.setBadgeText({tabId, text: "!"});
    respond({ok: false});
  });
  return true;
});
