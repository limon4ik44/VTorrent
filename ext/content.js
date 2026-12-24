(() => {
  if (window.top !== window) return;
  let btn = null, target = null;
  function make() {
    const b = document.createElement("div");
    b.textContent = "\u2193";
    b.title = "VTorrent";
    b.style.cssText = "position:fixed;z-index:2147483647;width:34px;height:34px;border-radius:17px;background:rgba(20,20,22,.82);color:#f2f2f3;font:600 17px/34px system-ui,sans-serif;text-align:center;cursor:pointer;display:none;opacity:0;transition:opacity .18s ease,transform .18s ease;transform:translateY(-4px);user-select:none;box-shadow:0 2px 10px rgba(0,0,0,.3)";
    b.addEventListener("click", e => { e.preventDefault(); e.stopPropagation(); chrome.runtime.sendMessage({video: true, url: location.href}); b.textContent = "\u2713"; setTimeout(() => b.textContent = "\u2193", 1400); });
    document.documentElement.appendChild(b);
    return b;
  }
  function place() {
    let best = null, area = 0;
    for (const v of document.querySelectorAll("video")) {
      const r = v.getBoundingClientRect();
      if (r.width < 240 || r.height < 140 || r.bottom < 0 || r.top > innerHeight) continue;
      if (r.width * r.height > area) { area = r.width * r.height; best = r; target = v; }
    }
    if (!best) { if (btn) { btn.style.opacity = "0"; btn.style.display = "none"; } return; }
    if (!btn) btn = make();
    btn.style.display = "block";
    btn.style.left = Math.max(8, Math.min(innerWidth - 44, best.right - 46)) + "px";
    btn.style.top = Math.max(8, best.top + 12) + "px";
    requestAnimationFrame(() => { btn.style.opacity = "1"; btn.style.transform = "none"; });
  }
  setInterval(place, 800);
  addEventListener("scroll", place, {passive: true});
})();
