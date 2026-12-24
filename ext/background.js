let on = true;
const skip = new Set();
chrome.storage.local.get({on: true}, v => { on = v.on; badge(); });
function badge() { chrome.action.setBadgeText({text: on ? "" : "off"}); }
function send(url) {
  return new Promise(res => chrome.runtime.sendNativeMessage("com.vtorrent.host", {url}, r => res(!chrome.runtime.lastError && r && r.ok)));
}
chrome.action.onClicked.addListener(() => { on = !on; chrome.storage.local.set({on}); badge(); });
chrome.downloads.onCreated.addListener(async item => {
  if (!on || skip.has(item.url)) return;
  const url = item.finalUrl || item.url;
  if (!/^https?:/i.test(url)) return;
  if (item.fileSize > 0 && item.fileSize < 1048576) return;
  chrome.downloads.cancel(item.id, async () => {
    chrome.downloads.erase({id: item.id});
    if (!(await send(url))) { skip.add(item.url); chrome.downloads.download({url: item.url}); }
  });
});
chrome.runtime.onInstalled.addListener(() => {
  chrome.contextMenus.create({id: "vt", title: "Скачать через VTorrent", contexts: ["link"]});
});
chrome.contextMenus.onClicked.addListener(info => { if (info.linkUrl) send(info.linkUrl); });
chrome.runtime.onMessage.addListener((m, sender) => {
  if (m && m.video && sender.tab) {
    new Promise(res => chrome.runtime.sendNativeMessage("com.vtorrent.host", {url: m.url, video: true}, r => res(!chrome.runtime.lastError && r && r.ok)));
  }
});
