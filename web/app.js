/* ZV-E10 Share - custom front-end (win/custom-share-web)
   Targets iOS Safari 13+ / Android Chrome. No optional chaining, no template-literal
   nesting, no modules: the whole file is embedded verbatim in the plugin .so. */
(function (global) {
'use strict';

var LS = {
  lang: 'zvp.lang', theme: 'zvp.theme', dens: 'zvp.dens', grp: 'zvp.grp',
  saved: 'zvp.saved', sq: 'zvp.savequality'
};
var PAGE = 48;

var S = {
  flt: 'all', dateFlt: '', grpDate: 1, dens: 'm', onlyUnsaved: 0,
  off: 0, items: [], fltTotal: 0, gen: Date.now(),
  galSel: {}, sdSel: {}, sdMode: 0,
  fsPath: 'A:/', fsParent: '', fsFiles: [],
  lastGrpDate: null, lastGrid: null, loading: 0, loadedOnce: 0,
  modIdx: -1, modList: [],
  saved: {}, savedDirty: 0, passSet: {},
  svList: [], svIdx: 0, svQuality: 'orig',
  pending: null, ftpTmr: null, statTmr: null, io: null
};

/* ------------------------------------------------------------- transport */
/* Sharing hands out a one-time token and keeps it in a cookie.  That cookie can
   expire or be cleared while this page sits open, so every /api/ call has to
   cope with a 401: reload, which lands on the PIN page rather than leaving the
   UI silently empty. */
function res(r) {
  if (r.status === 401) { global.location.reload(); throw 0; }
  return r.json();
}

/* ------------------------------------------------------------------ i18n */
function dicts() { return global.ZVP_I18N || {}; }
function langList() { return Object.keys(dicts()); }
function pickLang() {
  var want = null;
  var q = /[?&]lang=([A-Za-z-]+)/.exec(global.location.search);
  if (q) want = q[1];
  if (!want) { try { want = global.localStorage.getItem(LS.lang); } catch (e) { want = null; } }
  want = normLang(want);
  if (want && dicts()[want]) return want;
  // No explicit choice: follow the UI language this firmware was built with, so the
  // page matches the camera even when the phone is set to another language.
  if (global.ZVP_DEFAULT_LANG && dicts()[global.ZVP_DEFAULT_LANG]) return global.ZVP_DEFAULT_LANG;
  var navs = navigator.languages || [navigator.language || ''];
  for (var i = 0; i < navs.length; i++) {
    var c = normLang(navs[i]);
    if (c && dicts()[c]) return c;
  }
  var all = langList();
  return all.length ? all[0] : 'en';
}
function normLang(c) {
  if (!c) return '';
  c = String(c).toLowerCase().replace('_', '-');
  if (c.indexOf('zh-tw') === 0 || c.indexOf('zh-hk') === 0 || c.indexOf('zh-hant') === 0) return 'tw';
  if (c.indexOf('zh') === 0) return 'zh';
  if (c.indexOf('vi') === 0) return 'vi';
  if (c.indexOf('ja') === 0) return 'ja';
  if (c.indexOf('th') === 0) return 'th';
  if (c.indexOf('id') === 0 || c.indexOf('in') === 0) return 'id';
  if (c.indexOf('en') === 0) return 'en';
  return c.split('-')[0];
}
var curLang = 'en';
function T(k, vars) {
  var d = dicts();
  var s = (d[curLang] && d[curLang][k]);
  if (s === undefined && d.en) s = d.en[k];
  if (s === undefined) s = k;
  if (vars) {
    for (var v in vars) {
      if (Object.prototype.hasOwnProperty.call(vars, v)) {
        s = s.split('{' + v + '}').join(String(vars[v]));
      }
    }
  }
  return s;
}
var HTML_LANG = { zh: 'zh-CN', tw: 'zh-TW', en: 'en', vi: 'vi', ja: 'ja', th: 'th', id: 'id' };
function applyLang() {
  document.documentElement.setAttribute('lang', HTML_LANG[curLang] || curLang);
  document.title = T('app.title');
  each(document.querySelectorAll('[data-t]'), function (el) { el.textContent = T(el.getAttribute('data-t')); });
  each(document.querySelectorAll('[data-tp]'), function (el) { el.setAttribute('placeholder', T(el.getAttribute('data-tp'))); });
  each(document.querySelectorAll('[data-tt]'), function (el) {
    el.setAttribute('title', T(el.getAttribute('data-tt')));
    el.setAttribute('aria-label', T(el.getAttribute('data-tt')));
  });
  var more = $('btn-more');
  if (more) {
    more.textContent = (S.off > 0 && S.off < S.fltTotal)
      ? T('grid.loadMore') + ' (' + S.off + '/' + S.fltTotal + ')'
      : T('grid.loadMore');
  }
  applyPassPh();
  syncDateSel(S.dateLabels || [], 1);
  renderSel();
  renderSaveHint();
  rerenderGal();
  if (S.sdMode) renderFs();
  if ($('v-cfg').className.indexOf('on') >= 0) pollFtp();
  updateStatline();
}
function buildLangSel() {
  var sel = $('lang-sel'); if (!sel) return;
  var names = global.ZVP_LANG_NAMES || {};
  sel.innerHTML = '';
  langList().forEach(function (c) {
    var o = document.createElement('option');
    o.value = c; o.textContent = names[c] || c;
    sel.appendChild(o);
  });
  sel.value = curLang;
}

/* ------------------------------------------------------------------ utils */
function $(id) { return document.getElementById(id); }
/** Set a button's caption without destroying an icon that sits next to it. */
function setLabel(id, text) {
  var el = $(id); if (!el) return;
  var lbl = el.querySelector('.lbl');
  if (lbl) lbl.textContent = text; else el.textContent = text;
  if (el.hasAttribute('data-tt')) { el.setAttribute('title', text); el.setAttribute('aria-label', text); }
}
function each(nl, fn) { Array.prototype.forEach.call(nl, fn); }
function store(k, v) { try { global.localStorage.setItem(k, v); } catch (e) { /* private mode */ } }
function load(k) { try { return global.localStorage.getItem(k); } catch (e) { return null; } }
function enc(p) { return encodeURIComponent(p); }
function fmtSz(b) {
  b = +b || 0;
  if (b >= 1048576) return (b / 1048576).toFixed(1) + ' MB';
  if (b >= 1024) return Math.round(b / 1024) + ' KB';
  return b + ' B';
}
var toastTmr = null;
function toast(m) {
  var t = $('toast'); t.textContent = m; t.className = 'toast on';
  if (toastTmr) clearTimeout(toastTmr);
  toastTmr = setTimeout(function () { t.className = 'toast'; }, 2600);
}
function busy(on, txt, onStop) {
  $('busy').className = 'busy' + (on ? ' on' : '');
  $('busy-txt').textContent = txt || '';
  // Only a job that can actually be abandoned puts the button on screen.
  var b = $('busy-stop');
  if (b) { b.style.display = (on && onStop) ? '' : 'none'; b.onclick = onStop || null; }
}
function isIOS() {
  var ua = navigator.userAgent || '';
  if (/iPad|iPhone|iPod/.test(ua)) return true;
  return /Macintosh/.test(ua) && (navigator.maxTouchPoints || 0) > 1;
}
function origUrl(p) { return '/api/file?path=' + enc(p); }
function dlUrl(p) { return '/api/file?dl=1&path=' + enc(p); }
function thumbUrl(p, sz, prev) {
  return '/api/thumb?' + (prev ? 'preview=1&' : '') + 'path=' + enc(p) + '&v=' + (sz || 0) + '_' + S.gen;
}
function viewUrl(it) { return S.svQuality === 'prev' ? thumbUrl(it.path, it.size, 1) : origUrl(it.path); }

/* --------------------------------------------------------- saved marks */
function loadSaved() {
  S.saved = {};
  var raw = load(LS.saved); if (!raw) return;
  try {
    var a = JSON.parse(raw);
    if (a && a.length) for (var i = 0; i < a.length; i++) S.saved[a[i]] = 1;
  } catch (e) { /* ignore corrupt entry */ }
}
function flushSaved() {
  if (!S.savedDirty) return;
  S.savedDirty = 0;
  var k = Object.keys(S.saved);
  if (k.length > 3000) { k = k.slice(k.length - 3000); S.saved = {}; k.forEach(function (p) { S.saved[p] = 1; }); }
  store(LS.saved, JSON.stringify(k));
}
function markSaved(p) { if (!S.saved[p]) { S.saved[p] = 1; S.savedDirty = 1; } }
function clearSavedMarks() {
  S.saved = {}; S.savedDirty = 1; flushSaved();
  rerenderGal(); toast(T('toast.savedCleared'));
}

/* ------------------------------------------------------------------ theme */
function applyTheme(t) {
  document.documentElement.setAttribute('data-theme', t);
  var b = $('btn-theme');
  if (b) b.setAttribute('data-mode', t);
}
function cycleTheme() {
  var cur = document.documentElement.getAttribute('data-theme') || 'auto';
  var nxt = cur === 'auto' ? 'dark' : (cur === 'dark' ? 'light' : 'auto');
  applyTheme(nxt); store(LS.theme, nxt); toast(T('toast.theme.' + nxt));
}

/* ------------------------------------------------------------------ tabs */
function swTab(n) {
  $('v-gal').style.display = n ? 'none' : 'block';
  $('v-cfg').className = 'panel' + (n ? ' on' : '');
  $('t-gal').className = 'tab' + (n ? '' : ' on');
  $('t-cfg').className = 'tab' + (n ? ' on' : '');
  if (n) { loadCfg(); pollFtp(); }
}

/* ------------------------------------------------------------------ status */
function updateStatline() {
  fetch('/api/status', { cache: 'no-store' }).then(res).then(function (s) {
    var el = $('statline'); if (!el) return;
    var bits = [];
    if (s.ssid) bits.push(s.ssid);
    if (s.ip) bits.push(s.ip);
    bits.push(T('stat.media', { n: s.media_total, j: s.media_jpg, a: s.media_arw, v: s.media_mp4 }));
    el.innerHTML = '';
    var b = document.createElement('b');
    b.textContent = s.http_running ? T('stat.online') : T('stat.offline');
    el.appendChild(b);
    el.appendChild(document.createTextNode(' \u00B7 ' + bits.join(' \u00B7 ')));
  }).catch(function () { /* status line is cosmetic */ });
}

/* ------------------------------------------------------------------ gallery */
function resetGal() {
  S.off = 0; S.items = []; S.loadedOnce = 0; S.lastGrpDate = null; S.lastGrid = null;
  $('gal-body').innerHTML = ''; $('endline').style.display = 'none';
}
function setF(f, el) {
  S.sdMode = 0; S.flt = f; S.dateFlt = '';
  var ds = $('date-sel'); if (ds) ds.value = '';
  S.gen = Date.now();
  each(document.querySelectorAll('#kind-chips .chip'), function (c) { c.className = 'chip'; });
  if (el) el.className = 'chip on';
  $('v-grid-wrap').style.display = 'block';
  $('v-fs').style.display = 'none';
  resetGal(); renderSel(); loadMore();
}
function setDate(v) { S.dateFlt = v || ''; resetGal(); loadMore(); }
function toggleGrp() {
  S.grpDate = S.grpDate ? 0 : 1;
  store(LS.grp, String(S.grpDate));
  var b = $('btn-grp');
  b.className = 'chip sm' + (S.grpDate ? ' on' : '');
  b.textContent = T(S.grpDate ? 'group.byDate' : 'group.flat');
  rerenderGal();
}
function toggleUnsaved() {
  S.onlyUnsaved = S.onlyUnsaved ? 0 : 1;
  $('btn-unsaved').className = 'chip sm' + (S.onlyUnsaved ? ' on' : '');
  rerenderGal();
}
function setDens(d) {
  S.dens = d; store(LS.dens, d);
  each(document.querySelectorAll('#dens .dn'), function (b) {
    b.className = 'dn' + (b.getAttribute('data-d') === d ? ' on' : '');
  });
  each(document.querySelectorAll('.grid'), function (g) { g.className = 'grid ' + d; });
}
function visibleItems() {
  if (!S.onlyUnsaved) return S.items;
  return S.items.filter(function (it) { return !S.saved[it.path]; });
}
function mkCard(it) {
  var div = document.createElement('div');
  div.className = 'item' + (S.galSel[it.path] ? ' sel' : '');
  div.setAttribute('data-path', it.path);
  div.setAttribute('data-kind', it.kind);

  var bd = document.createElement('span');
  bd.className = 'badge'; bd.textContent = it.kind; div.appendChild(bd);

  var ck = document.createElement('div');
  ck.className = 'chk'; ck.textContent = '\u2713';
  ck.onclick = function (e) { e.stopPropagation(); togglePick(S.galSel, it.path); };
  div.appendChild(ck);

  var tw = document.createElement('div');
  tw.className = 'twrap';
  tw.onclick = function () { openMod(it); };
  var ph = document.createElement('div'); ph.className = 'ph'; tw.appendChild(ph);
  var im = document.createElement('img');
  im.className = 'thumb'; im.loading = 'lazy'; im.alt = it.name;
  im.onload = function () { im.className = 'thumb rdy'; if (ph.parentNode) ph.parentNode.removeChild(ph); };
  im.onerror = function () { if (ph.parentNode) ph.parentNode.removeChild(ph); };
  im.src = thumbUrl(it.path, it.size, 0);
  tw.appendChild(im);
  if (it.kind === 'mp4') { var pl = document.createElement('div'); pl.className = 'play'; pl.textContent = '\u25B6'; tw.appendChild(pl); }
  if (S.saved[it.path]) { var sv = document.createElement('span'); sv.className = 'svd'; sv.textContent = T('saved.badge'); tw.appendChild(sv); }
  div.appendChild(tw);

  var mt = document.createElement('div'); mt.className = 'meta';
  var nm = document.createElement('span'); nm.className = 'nm'; nm.textContent = it.name; mt.appendChild(nm);
  var sz = document.createElement('span'); sz.textContent = fmtSz(it.size); mt.appendChild(sz);
  div.appendChild(mt);
  return div;
}
function newGrid() {
  var g = document.createElement('div');
  g.className = 'grid ' + S.dens;
  return g;
}
function appendCards(list) {
  var body = $('gal-body');
  if (!S.grpDate) {
    if (!S.lastGrid) { S.lastGrid = newGrid(); body.appendChild(S.lastGrid); }
    list.forEach(function (it) { S.lastGrid.appendChild(mkCard(it)); });
    return;
  }
  list.forEach(function (it) {
    var dk = it.date || T('date.unknown');
    if (dk !== S.lastGrpDate || !S.lastGrid) {
      S.lastGrpDate = dk;
      var hd = document.createElement('div'); hd.className = 'dgrp-hd';
      var sp = document.createElement('span');
      var strong = document.createElement('div'); strong.textContent = dk; sp.appendChild(strong);
      var cnt = document.createElement('small'); cnt.setAttribute('data-daycount', dk); sp.appendChild(cnt);
      hd.appendChild(sp);
      var bt = document.createElement('button');
      bt.className = 'dgrp-sel'; bt.textContent = T('group.selectDay');
      bt.onclick = function () { selByDate(dk); };
      hd.appendChild(bt);
      body.appendChild(hd);
      S.lastGrid = newGrid(); body.appendChild(S.lastGrid);
    }
    S.lastGrid.appendChild(mkCard(it));
  });
  updateDayCounts();
}
function updateDayCounts() {
  var vis = visibleItems();
  each(document.querySelectorAll('[data-daycount]'), function (el) {
    var dk = el.getAttribute('data-daycount');
    var n = vis.filter(function (it) { return (it.date || T('date.unknown')) === dk; }).length;
    el.textContent = T('group.dayCount', { n: n });
  });
}
function rerenderGal() {
  S.lastGrpDate = null; S.lastGrid = null;
  var body = $('gal-body'); if (!body) return;
  body.innerHTML = '';
  var vis = visibleItems();
  if (!vis.length) {
    if (S.items.length) emptyMsg('saved.allSaved');
    else if (S.loadedOnce && !S.loading) emptyMsg('grid.empty');
    return;
  }
  appendCards(vis);
}
function emptyMsg(key) {
  var d = document.createElement('div'); d.className = 'empty'; d.textContent = T(key);
  $('gal-body').appendChild(d);
}
function selByDate(dk) {
  var sub = visibleItems().filter(function (it) { return (it.date || T('date.unknown')) === dk; });
  if (!sub.length) return;
  var allOn = sub.every(function (it) { return !!S.galSel[it.path]; });
  sub.forEach(function (it) { if (allOn) delete S.galSel[it.path]; else S.galSel[it.path] = 1; });
  renderSel();
}
function syncDateSel(dates, keep) {
  var sel = $('date-sel'); if (!sel) return;
  S.dateLabels = dates || [];
  var prev = S.dateFlt;
  sel.innerHTML = '';
  var o0 = document.createElement('option'); o0.value = ''; o0.textContent = T('date.all'); sel.appendChild(o0);
  (dates || []).forEach(function (ds) {
    var o = document.createElement('option'); o.value = ds; o.textContent = ds; sel.appendChild(o);
  });
  sel.value = keep ? prev : '';
}
function setCount(id, n) { var e = $(id); if (e) e.textContent = (n === undefined ? '' : n); }
function loadMore() {
  if (S.loading) return;
  S.loading = 1;
  var firstPage = (S.off === 0);
  var url = '/api/media?type=' + S.flt + '&offset=' + S.off + '&limit=' + PAGE +
    (S.dateFlt ? '&date=' + enc(S.dateFlt) : '') + '&_=' + S.gen;
  fetch(url, { cache: 'no-store' }).then(res).then(function (d) {
    setCount('n-all', d.total); setCount('n-jpg', d.jpg); setCount('n-arw', d.arw); setCount('n-mp4', d.mp4);
    if (S.off === 0) syncDateSel(d.dates, 1);
    S.fltTotal = (d.filtered !== undefined) ? d.filtered : d.total;
    var list = d.items || [];
    list.forEach(function (it) { S.items.push(it); });
    S.off += list.length;
    S.loading = 0;
    S.loadedOnce = 1;
    if (firstPage) {
      rerenderGal();
    } else {
      var fresh = S.onlyUnsaved
        ? list.filter(function (it) { return !S.saved[it.path]; })
        : list;
      if (fresh.length) appendCards(fresh); else updateDayCounts();
    }
    renderSel();
    var bm = $('btn-more');
    if (S.off < S.fltTotal && list.length > 0) {
      bm.style.display = 'inline-flex';
      bm.textContent = T('grid.loadMore') + ' (' + S.off + '/' + S.fltTotal + ')';
      $('endline').style.display = 'none';
    } else {
      bm.style.display = 'none';
      $('endline').style.display = S.items.length ? 'block' : 'none';
    }
  }).catch(function () { S.loading = 0; toast(T('toast.loadFail')); });
}
function refreshCur() {
  if (S.sdMode) { loadFs(S.fsPath); toast(T('toast.dirRefreshed')); return; }
  rescan();
}
function rescan() {
  toast(T('toast.scanning'));
  fetch('/api/scan', { method: 'POST', cache: 'no-store' }).then(function () {
    S.gen = Date.now(); resetGal(); loadMore(); updateStatline(); toast(T('toast.galRefreshed'));
  }).catch(function () { toast(T('toast.netErr')); });
}

/* ------------------------------------------------------------------ select */
function curSel() { return S.sdMode ? S.sdSel : S.galSel; }
function togglePick(bag, p) { if (bag[p]) delete bag[p]; else bag[p] = 1; renderSel(); }
function renderSel() {
  var s = curSel(), c = Object.keys(s).length;
  each(document.querySelectorAll('.item'), function (d) {
    d.className = 'item' + (S.galSel[d.getAttribute('data-path')] ? ' sel' : '');
  });
  each(document.querySelectorAll('.fsrow'), function (d) {
    d.className = 'fsrow' + (S.sdSel[d.getAttribute('data-path')] ? ' sel' : '');
  });
  $('sel-cnt').textContent = T('dock.selected', { n: c });
  $('dock').className = 'dock' + (c ? ' show' : '');
  var src = S.sdMode ? S.fsFiles : visibleItems();
  var allOn = src.length > 0 && src.every(function (it) { return !!s[it.path]; });
  setLabel('btn-all', T(allOn ? 'bar.deselectAll' : 'bar.selectAll'));
}
function clearSel() { if (S.sdMode) S.sdSel = {}; else S.galSel = {}; renderSel(); }
function toggleAll() {
  var src = S.sdMode ? S.fsFiles : visibleItems();
  var s = curSel();
  var allOn = src.length > 0 && src.every(function (it) { return !!s[it.path]; });
  if (S.sdMode) S.sdSel = {}; else S.galSel = {};
  s = curSel();
  if (!allOn) src.forEach(function (it) { s[it.path] = 1; });
  renderSel();
}
function selectedItems() {
  var ks = Object.keys(curSel());
  var pool = S.sdMode ? S.fsFiles : S.items;
  return ks.map(function (p) {
    for (var i = 0; i < pool.length; i++) if (pool[i].path === p) return pool[i];
    return { path: p, name: p.split('/').pop(), kind: guessKind(p), size: 0 };
  });
}
function guessKind(p) {
  var m = /\.([A-Za-z0-9]+)$/.exec(p || '');
  var e = m ? m[1].toLowerCase() : '';
  if (e === 'jpg' || e === 'jpeg') return 'jpg';
  if (e === 'arw') return 'arw';
  if (e === 'mp4') return 'mp4';
  return 'file';
}

/* ------------------------------------------------------------------ sd card */
function openSdMode(el) {
  S.sdMode = 1;
  each(document.querySelectorAll('#kind-chips .chip'), function (c) { c.className = 'chip'; });
  if (el) el.className = 'chip on';
  $('v-grid-wrap').style.display = 'none';
  $('v-fs').style.display = 'block';
  renderSel(); loadFs(S.fsPath);
}
function fsUp() { if (S.fsParent) loadFs(S.fsParent); }
function loadFs(p) {
  fetch('/api/fs?path=' + enc(p || '') + '&_=' + Date.now(), { cache: 'no-store' })
    .then(res)
    .then(function (d) {
      if (!d.ok) { toast(d.err || T('toast.dirFail')); return; }
      S.fsPath = d.path || 'A:/'; S.fsParent = d.parent || '';
      S.fsFiles = []; S.fsData = d;
      renderFs();
    }).catch(function () { toast(T('toast.netErr')); });
}
function renderFs() {
  var d = S.fsData; if (!d) return;
  $('fs-path').textContent = S.fsPath;
  $('fs-up').disabled = !S.fsParent;
  var dr = $('fs-drives'); dr.innerHTML = '';
  (d.drives || []).forEach(function (dv) {
    var b = document.createElement('button');
    b.className = 'chip sm' + (S.fsPath.indexOf(dv) === 0 ? ' on' : '');
    b.textContent = dv;
    b.onclick = function () { loadFs(dv); };
    dr.appendChild(b);
  });
  var ls = $('fs-list'); ls.innerHTML = ''; S.fsFiles = [];
  if (!(d.items || []).length) {
    var em = document.createElement('div'); em.className = 'empty'; em.textContent = T('fs.empty');
    ls.appendChild(em); renderSel(); return;
  }
  (d.items || []).forEach(function (it) {
    var row = document.createElement('div');
    row.className = 'fsrow' + (S.sdSel[it.path] ? ' sel' : '');
    row.setAttribute('data-path', it.path);
    if (!it.is_dir && (it.kind === 'jpg' || it.kind === 'arw' || it.kind === 'mp4')) {
      var tw = document.createElement('div'); tw.className = 'fsth-wrap';
      var im = document.createElement('img'); im.className = 'fsth'; im.loading = 'lazy'; im.alt = it.name;
      im.src = thumbUrl(it.path, it.size, 0); tw.appendChild(im);
      if (it.kind === 'mp4') { var pl = document.createElement('div'); pl.className = 'fsth-play'; pl.textContent = '\u25B6'; tw.appendChild(pl); }
      row.appendChild(tw);
    } else {
      var ic = document.createElement('div');
      ic.className = 'fsic' + (it.is_dir ? ' dir' : '');
      ic.textContent = it.is_dir ? 'DIR' : (it.kind === 'file' ? 'FILE' : it.kind);
      row.appendChild(ic);
    }
    var info = document.createElement('div'); info.className = 'fsinfo';
    var nm = document.createElement('div'); nm.className = 'fsnm'; nm.textContent = it.name; info.appendChild(nm);
    var sz = document.createElement('div'); sz.className = 'fssz';
    sz.textContent = it.is_dir ? T('fs.folder') : (String(it.kind).toUpperCase() + ' \u00B7 ' + fmtSz(it.size));
    info.appendChild(sz); row.appendChild(info);
    if (it.is_dir) {
      row.onclick = function () { loadFs(it.path); };
      var ar = document.createElement('span'); ar.style.color = 'var(--sub)'; ar.textContent = '\u203A';
      row.appendChild(ar);
    } else {
      S.fsFiles.push(it);
      row.onclick = function () {
        if (it.kind === 'jpg' || it.kind === 'arw' || it.kind === 'mp4') openMod(it);
        else togglePick(S.sdSel, it.path);
      };
      var dl = document.createElement('a');
      dl.className = 'btn sm'; dl.textContent = T('fs.download');
      dl.href = dlUrl(it.path); dl.download = it.name;
      dl.onclick = function (e) { e.stopPropagation(); };
      row.appendChild(dl);
      var cb = document.createElement('div');
      cb.className = 'chk'; cb.style.position = 'static'; cb.textContent = '\u2713';
      cb.onclick = function (e) { e.stopPropagation(); togglePick(S.sdSel, it.path); };
      row.appendChild(cb);
    }
    ls.appendChild(row);
  });
  renderSel();
}

/* ------------------------------------------------------------------ lightbox */
function openMod(it) {
  S.modList = S.sdMode ? S.fsFiles : visibleItems();
  S.modIdx = -1;
  for (var i = 0; i < S.modList.length; i++) if (S.modList[i].path === it.path) { S.modIdx = i; break; }
  if (S.modIdx < 0) { S.modList = [it]; S.modIdx = 0; }
  showMod();
  $('mod').className = 'modal on';
}
function showMod() {
  var it = S.modList[S.modIdx]; if (!it) return;
  var bits = [it.name];
  if (it.size) bits.push(fmtSz(it.size));
  if (it.date) bits.push(it.date + (it.time ? ' ' + it.time : ''));
  $('mod-name').textContent = bits.join('  \u00B7  ');
  var dl = $('mod-dl');
  dl.href = dlUrl(it.path); dl.download = it.name;
  dl.textContent = T(it.kind === 'mp4' ? 'lb.downloadVideo' : 'lb.download');
  var sv = $('mod-save');
  sv.style.display = (it.kind === 'jpg') ? 'inline-flex' : 'none';
  $('mod-prev').disabled = S.modIdx <= 0;
  $('mod-next').disabled = S.modIdx >= S.modList.length - 1;
  var im = $('mod-img'), vd = $('mod-vid');
  if (it.kind === 'mp4') {
    im.style.display = 'none'; im.removeAttribute('src');
    vd.style.display = 'block';
    vd.poster = thumbUrl(it.path, it.size, 1);
    vd.src = origUrl(it.path);
  } else {
    vd.pause(); vd.removeAttribute('src'); vd.load(); vd.style.display = 'none';
    im.style.display = 'block';
    im.onerror = function () { im.onerror = null; if (it.kind === 'jpg') im.src = origUrl(it.path); };
    im.src = thumbUrl(it.path, it.size, 1);
  }
}
function modStep(d) {
  var n = S.modIdx + d;
  if (n < 0 || n >= S.modList.length) return;
  S.modIdx = n; showMod();
}
function closeMod() {
  $('mod').className = 'modal';
  $('mod-img').removeAttribute('src');
  var vd = $('mod-vid'); vd.pause(); vd.removeAttribute('src'); vd.load(); vd.style.display = 'none';
}
function saveOne() {
  var it = S.modList[S.modIdx]; if (!it) return;
  closeMod(); startSave([it]);
}

/* ------------------------------------------------- save straight to Photos */
function canShareFiles() {
  try {
    if (!navigator.share || !navigator.canShare) return false;
    var f = new File([new Blob(['z'], { type: 'image/jpeg' })], 'probe.jpg', { type: 'image/jpeg' });
    return !!navigator.canShare({ files: [f] });
  } catch (e) { return false; }
}
function saveModeName() {
  if (canShareFiles()) return 'share';
  if (isIOS()) return 'ios';
  return 'download';
}
function renderSaveHint() {
  var el = $('save-mode-hint'); if (!el) return;
  el.textContent = T('save.mode.' + saveModeName());
}
function saveSel() {
  var list = selectedItems();
  if (!list.length) return;
  startSave(list);
}
function startSave(list) {
  var photos = list.filter(function (it) { return it.kind === 'jpg'; });
  var others = list.length - photos.length;
  var mode = saveModeName();
  if (mode === 'share') {
    /* Khong tu quyet loai nao "dang duoc luu" nua: dua het len he thong,
       chinh no tra loi nhan duoc gi. Xem largestShareable(). */
    if (!list.length) { toast(T('toast.noPhoto')); return; }
    prepareShare(list.slice(), 0);
    return;
  }
  if (!photos.length) {
    toast(T('toast.noPhoto'));
    dlList(list, 0, 1);   // quiet: do not overwrite the explanation we just showed
    return;
  }
  if (others > 0) toast(T('toast.photoOnly', { n: others }));
  if (mode === 'ios') svOpen(photos);
  else dlList(photos, 1);
}

/* --- path A: Web Share API (secure context; iOS => "Save N Images" to Photos) */
var SHARE_MAX_BYTES = 350 * 1024 * 1024;
/* May anh chi sinh bon kind, xem zvp_share_classify_media() ben C:
   jpg (.jpg/.jpeg) - arw (.arw) - mp4 (.mp4) - file (con lai). */
var SHARE_MIME = { jpg: 'image/jpeg', arw: 'image/x-sony-arw', mp4: 'video/mp4' };
function mimeOf(it) { return SHARE_MIME[it.kind] || 'application/octet-stream'; }
/* He thong khong nhan ca lo thi nhuong dan, bo tu loai de bi tu choi nhat,
   thay vi choi thang. Tra ve tap lon nhat ma no chiu nhan. */
var SHARE_DROP_ORDER = ['file', 'arw', 'mp4'];
function largestShareable(files, items) {
  if (!navigator.canShare) return null;
  try { if (files.length && navigator.canShare({ files: files })) return { files: files, items: items }; }
  catch (e) { /* vai trinh duyet nem loi khi gap kieu la */ }
  for (var i = 0; i < SHARE_DROP_ORDER.length; i++) {
    var drop = SHARE_DROP_ORDER.slice(0, i + 1);
    var nf = [], ni = [];
    for (var j = 0; j < items.length; j++) {
      if (drop.indexOf(items[j].kind) < 0) { nf.push(files[j]); ni.push(items[j]); }
    }
    if (!nf.length) continue;
    try { if (navigator.canShare({ files: nf })) return { files: nf, items: ni }; } catch (e) {}
  }
  return null;
}
function prepareShare(list, skipped) {
  var total = 0;
  list.forEach(function (it) { total += (+it.size || 0); });
  if (total > SHARE_MAX_BYTES) {
    toast(T('toast.batchTooBig', {
      mb: Math.round(total / 1048576), max: Math.round(SHARE_MAX_BYTES / 1048576)
    }));
    return;
  }
  busy(true, T('save.preparing', { i: 0, n: list.length }));
  var files = [];
  var chain = Promise.resolve();
  list.forEach(function (it, i) {
    chain = chain.then(function () {
      busy(true, T('save.preparing', { i: i + 1, n: list.length }));
      return fetch(origUrl(it.path), { cache: 'no-store' }).then(function (r) {
        if (r.status === 401) { global.location.reload(); throw 0; }
        if (!r.ok) throw new Error('http ' + r.status);
        return r.blob();
      }).then(function (b) {
        files.push(new File([b], it.name, { type: mimeOf(it) }));
      });
    });
  });
  chain.then(function () {
    busy(false);
    if (!files.length) { toast(T('toast.shareFail')); return; }
    var pick = largestShareable(files, list);
    if (!pick) { toast(T('toast.shareFail')); return; }
    S.pending = { files: pick.files, items: pick.items,
                  skipped: (skipped || 0) + (files.length - pick.files.length) };
    askShare();
  }).catch(function () {
    busy(false); toast(T('toast.shareFail'));
  });
}
function askShare() {
  var p = S.pending; if (!p) return;
  var t = $('toast');
  t.innerHTML = '';
  var sp = document.createElement('span');
  sp.textContent = (p.skipped ? T('toast.sheetSkipped', { n: p.skipped }) + '  ' : '') +
    T('save.ready', { n: p.files.length }) + '  ';
  t.appendChild(sp);
  var b = document.createElement('button');
  b.className = 'btn sm pri'; b.textContent = T('save.openSheet');
  b.onclick = doShare;
  t.appendChild(b);
  t.className = 'toast on';
  if (toastTmr) clearTimeout(toastTmr);
  toastTmr = setTimeout(function () { t.className = 'toast'; t.innerHTML = ''; }, 12000);
}
function doShare() {
  var p = S.pending; if (!p) return;
  $('toast').className = 'toast'; $('toast').innerHTML = '';
  navigator.share({ files: p.files, title: T('app.title') }).then(function () {
    p.items.forEach(function (it) { markSaved(it.path); });
    flushSaved(); rerenderGal(); clearSel();
    toast(T('toast.shareDone', { n: p.files.length }));
    S.pending = null;
  }).catch(function (e) {
    if (e && e.name === 'AbortError') { toast(T('toast.shareCancel')); return; }
    toast(T('toast.shareFail'));
  });
}

/* --- path B: iOS long-press assistant (plain HTTP has no Web Share API) */
function svOpen(list) {
  S.svList = list; S.svIdx = 0;
  $('sv-hint').innerHTML = '';
  var h = $('sv-hint');
  var strong = document.createElement('b'); strong.textContent = T('save.ios.step1');
  h.appendChild(strong);
  h.appendChild(document.createTextNode(' ' + T('save.ios.step2')));
  $('saver').className = 'saver on';
  svShow();
}
function svShow() {
  var it = S.svList[S.svIdx]; if (!it) { svClose(); return; }
  $('sv-img').src = viewUrl(it);
  $('sv-img').alt = it.name;
  $('sv-meta').textContent = it.name + '  \u00B7  ' + fmtSz(it.size) + (it.date ? '  \u00B7  ' + it.date : '');
  $('sv-prog').textContent = (S.svIdx + 1) + ' / ' + S.svList.length;
  $('sv-prev').disabled = S.svIdx <= 0;
  $('sv-next').textContent = T(S.svIdx >= S.svList.length - 1 ? 'save.finish' : 'save.saved');
}
function svStep(d) {
  var n = S.svIdx + d;
  if (n < 0 || n >= S.svList.length) return;
  S.svIdx = n; svShow();
}
function svMarkNext() {
  var it = S.svList[S.svIdx];
  if (it) markSaved(it.path);
  if (S.svIdx >= S.svList.length - 1) {
    flushSaved(); svClose();
    toast(T('toast.saveDone', { n: S.svList.length }));
    clearSel(); rerenderGal();
    return;
  }
  S.svIdx++; svShow();
}
function svClose() {
  $('saver').className = 'saver';
  $('sv-img').removeAttribute('src');
  flushSaved(); rerenderGal();
}
function setSaveQuality(v) { S.svQuality = v; store(LS.sq, v); if ($('saver').className.indexOf('on') >= 0) svShow(); }

/* --- path C: plain sequential download */
/* This used to fire one <a download> every 420 ms and hope: a finished file
   looked exactly like a failed one, a 25 MB raw crawling over Wi-Fi showed
   nothing at all, and once started it could not be called off.  Fetch them one
   at a time instead, the way sharing already does, so the count on screen is
   the true one, a failure is counted rather than lost, and Stop stops it. */
function dlList(list, mark, quiet) {
  if (!list.length) return;
  var i = 0, done = 0, failed = 0, stop = 0;
  function halt() { stop = 1; }

  function finish() {
    busy(false);
    if (mark && done) { flushSaved(); rerenderGal(); }
    if (stop) toast(T('toast.dlStopped', { n: done }));
    else if (failed) toast(T('toast.dlSomeFail', { n: done, f: failed }));
    else if (!quiet) toast(T('toast.dlDone', { n: done }));
  }

  (function nxt() {
    if (stop || i >= list.length) { finish(); return; }
    var it = list[i++];
    busy(true, T('toast.dlProg', { i: i, n: list.length, name: it.name }), halt);
    fetch(dlUrl(it.path), { cache: 'no-store' }).then(function (r) {
      if (r.status === 401) { global.location.reload(); throw 0; }
      if (!r.ok) throw new Error('http ' + r.status);
      return r.blob();
    }).then(function (b) {
      var u = URL.createObjectURL(b);
      var a = document.createElement('a');
      a.href = u; a.download = it.name;
      document.body.appendChild(a); a.click(); document.body.removeChild(a);
      // The browser still needs the blob after the click; let go of it later.
      setTimeout(function () { URL.revokeObjectURL(u); }, 60000);
      done++; if (mark) markSaved(it.path);
      nxt();
    }).catch(function (e) {
      if (e === 0) return;  // the 401 reload is already under way
      failed++; nxt();
    });
  })();
}
function dlSel() { var l = selectedItems(); if (l.length) dlList(l); }

/* ------------------------------------------------------------------ ftp */
function pushSel() {
  var ks = Object.keys(curSel());
  if (!ks.length) return;
  fetch('/api/ftp_push', {
    method: 'POST', headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ paths: ks })
  }).then(res).then(function (res) {
    if (!res.ok) { toast(res.err || T('toast.ftpNeedUrl')); return; }
    toast(T('toast.ftpQueued', { n: res.queued }));
    clearSel();
  }).catch(function () { toast(T('toast.netErr')); });
}
function pushPending() {
  fetch('/api/ftp_push', { method: 'POST', body: '{}' })
    .then(res).then(function (res) {
      if (!res.ok) { toast(res.err || T('toast.ftpNeedUrl')); return; }
      toast(T('toast.ftpQueued', { n: res.queued })); pollFtp();
    }).catch(function () { toast(T('toast.netErr')); });
}
function pollFtp() {
  fetch('/api/ftp_status', { cache: 'no-store' }).then(res).then(function (s) {
    var el = $('ftp-st');
    if (el) {
      el.textContent = T('cfg.ftp.stat', {
        s: s.status || '-', ok: s.sent_ok, q: s.queued,
        p: s.uploading ? (' ' + s.pct + '%') : '', k: (s.kbps > 0) ? (' \u00B7 ' + s.kbps + ' KB/s') : ''
      });
    }
    if (!S.ftpTmr) {
      S.ftpTmr = setInterval(function () {
        if ($('v-cfg').className.indexOf('on') >= 0) pollFtp();
      }, 1800);
    }
  }).catch(function () { /* settings tab may be closed */ });
}
function fillMyIp() {
  fetch('/api/myip').then(res).then(function (d) {
    if (!d.ok || !d.ip) { toast(T('toast.ipFail')); return; }
    var el = $('ftp_url');
    var cur = (el.value || '').trim();
    if (cur) {
      var m = cur.match(/^([a-zA-Z]+:\/\/)?([^:\/]+)(:\d+)?(\/.*)?$/);
      var proto = (m && m[1]) ? m[1] : 'ftp://';
      var port = (m && m[3]) ? m[3] : ':2121';
      var pth = (m && m[4]) ? m[4] : '';
      el.value = proto + d.ip + port + pth;
    } else {
      el.value = 'ftp://' + d.ip + ':2121';
    }
    toast(T('toast.ipFilled', { ip: d.ip }));
  }).catch(function () { toast(T('toast.netErr')); });
}

/* ------------------------------------------------------------------ config */
var TXT_KEYS = ['wifi_mode', 'ap_ssid', 'ap_channel', 'sta_ssid',
  'ftp_url', 'ftp_user', 'ftp_remote_dir'];
/* The camera reports whether each password is stored, never the password
   itself, so these three are write-only: blank means "keep what is there". */
var PASS_KEYS = ['ap_pass', 'sta_pass', 'ftp_pass'];
var CHK_KEYS = ['ftp_enabled', 'ftp_auto_push', 'ftp_include_raw'];
function loadCfg() {
  fetch('/api/config', { cache: 'no-store' }).then(res).then(function (c) {
    TXT_KEYS.forEach(function (k) { var el = $(k); if (el && c[k] !== undefined) el.value = c[k]; });
    CHK_KEYS.forEach(function (k) { var el = $(k); if (el) el.checked = !!c[k]; });
    PASS_KEYS.forEach(function (k) { S.passSet[k] = !!c[k + '_set']; $(k).value = ''; });
    applyPassPh();
  }).catch(function () { toast(T('toast.netErr')); });
}
/* The camera reports only whether a password exists.  When it does, say so in
   place of the field's own hint; when it does not, that hint is already the
   right words, so reuse it rather than carry a second string for the same box. */
function applyPassPh() {
  PASS_KEYS.forEach(function (k) {
    var el = $(k); if (!el) return;
    var own = el.getAttribute('data-tp');
    el.setAttribute('placeholder',
      S.passSet[k] ? T('cfg.pass.keep') : (own ? T(own) : ''));
  });
}
function saveCfg(apply) {
  var o = {};
  ['ap_ssid', 'sta_ssid', 'ftp_url', 'ftp_user', 'ftp_remote_dir']
    .forEach(function (k) { o[k] = $(k).value; });
  // Send a password only when one was typed: the camera reads an absent field
  // as "unchanged", which is what an untouched form should mean.
  PASS_KEYS.forEach(function (k) { var v = $(k).value; if (v) o[k] = v; });
  o.wifi_mode = +$('wifi_mode').value;
  o.ap_channel = +$('ap_channel').value;
  CHK_KEYS.forEach(function (k) { o[k] = $(k).checked ? 1 : 0; });
  if (o.ap_pass && o.ap_pass.length < 8) { toast(T('toast.apPassShort')); return; }
  fetch('/api/config', {
    method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(o)
  }).then(res).then(function (res) {
    if (!res.ok) { toast(T('toast.cfgFail')); return; }
    if (!apply) { toast(T('toast.cfgSaved')); return; }
    toast(T('toast.cfgApply'));
    fetch('/api/apply_wifi', { method: 'POST' });
  }).catch(function () { toast(T('toast.netErr')); });
}
function eye(id, btn) {
  var el = $(id); if (!el) return;
  el.type = (el.type === 'password') ? 'text' : 'password';
  btn.style.color = (el.type === 'text') ? 'var(--ac)' : 'var(--sub)';
}

/* ------------------------------------------------------------------ input */
function bindGestures() {
  var stage = $('mod-stage'), x0 = 0, y0 = 0, t0 = 0, armed = 0;

  function dragStart(x, y) { x0 = x; y0 = y; t0 = Date.now(); armed = 1; }
  function dragEnd(x, y) {
    if (!armed) return;
    armed = 0;
    var dx = x - x0, dy = y - y0;
    if (Date.now() - t0 > 700) return;
    if (Math.abs(dx) > 52 && Math.abs(dx) > Math.abs(dy) * 1.6) modStep(dx < 0 ? 1 : -1);
    else if (dy > 90 && Math.abs(dy) > Math.abs(dx) * 1.6) closeMod();
  }

  if (stage) {
    if (global.PointerEvent) {
      // One path for finger, pen and mouse, so dragging flips the photo on a
      // desktop too instead of only on a touchscreen.
      stage.addEventListener('pointerdown', function (e) {
        if (e.pointerType === 'mouse' && e.button !== 0) return;
        dragStart(e.clientX, e.clientY);
        // Stop the browser from starting its own image drag mid-gesture.
        if (e.pointerType === 'mouse') e.preventDefault();
      });
      stage.addEventListener('pointerup', function (e) { dragEnd(e.clientX, e.clientY); });
      stage.addEventListener('pointercancel', function () { armed = 0; });
      stage.addEventListener('pointerleave', function () { armed = 0; });
    } else {
      stage.addEventListener('touchstart', function (e) {
        if (!e.touches || e.touches.length !== 1) return;
        dragStart(e.touches[0].clientX, e.touches[0].clientY);
      }, { passive: true });
      stage.addEventListener('touchend', function (e) {
        if (!e.changedTouches || !e.changedTouches.length) return;
        dragEnd(e.changedTouches[0].clientX, e.changedTouches[0].clientY);
      }, { passive: true });
    }
  }
  document.addEventListener('keydown', function (e) {
    if ($('mod').className.indexOf('on') < 0) return;
    if (e.key === 'ArrowRight') modStep(1);
    else if (e.key === 'ArrowLeft') modStep(-1);
    else if (e.key === 'Escape') closeMod();
  });
}
/* The chip and tool rows scroll sideways whenever the window is too narrow to
   hold them. A finger drags them already; a mouse had only the wheel, so give
   it the same drag — and swallow the click that ends a real drag, or letting go
   over a chip would also press it. */
function bindDragScroll() {
  if (!global.PointerEvent) return;
  each(document.querySelectorAll('.bar,.subbar,.chips'), function (row) {
    var px = 0, sl = 0, on = 0, moved = 0;
    row.addEventListener('pointerdown', function (e) {
      moved = 0;
      if (e.pointerType === 'touch' || e.button !== 0) return;
      if (row.scrollWidth <= row.clientWidth + 1) return;
      px = e.clientX; sl = row.scrollLeft; on = 1;
    });
    row.addEventListener('pointermove', function (e) {
      if (!on) return;
      var d = e.clientX - px;
      if (!moved && Math.abs(d) < 4) return;
      moved = 1;
      row.scrollLeft = sl - d;
      e.preventDefault();
      e.stopPropagation();
    });
    function stop() { on = 0; }
    row.addEventListener('pointerup', stop);
    row.addEventListener('pointercancel', stop);
    row.addEventListener('pointerleave', stop);
    row.addEventListener('click', function (e) {
      if (moved) { e.preventDefault(); e.stopPropagation(); }
    }, true);
  });
}
function bindInfinite() {
  if (!global.IntersectionObserver) return;
  var sentinel = $('endline');
  S.io = new IntersectionObserver(function (ents) {
    for (var i = 0; i < ents.length; i++) {
      if (ents[i].isIntersecting && $('btn-more').style.display !== 'none') loadMore();
    }
  }, { rootMargin: '600px' });
  S.io.observe($('btn-more'));
  if (sentinel) S.io.observe(sentinel);
}

/* ------------------------------------------------------------------ boot */
function init() {
  curLang = pickLang();
  buildLangSel();
  applyTheme(load(LS.theme) || 'auto');
  var d = load(LS.dens); if (d === 's' || d === 'm' || d === 'l') S.dens = d;
  var g = load(LS.grp); if (g === '0') S.grpDate = 0;
  var q = load(LS.sq); if (q === 'prev' || q === 'orig') S.svQuality = q;
  loadSaved();
  applyLang();
  setDens(S.dens);
  $('btn-grp').className = 'chip sm' + (S.grpDate ? ' on' : '');
  $('btn-grp').textContent = T(S.grpDate ? 'group.byDate' : 'group.flat');
  $('save_quality').value = S.svQuality;
  bindGestures();
  bindDragScroll();
  bindInfinite();
  loadMore();
  updateStatline();
  S.statTmr = setInterval(updateStatline, 15000);
}
function setLang(c) {
  if (!dicts()[c]) return;
  curLang = c; store(LS.lang, c);
  applyLang();
  $('btn-grp').textContent = T(S.grpDate ? 'group.byDate' : 'group.flat');
  renderSel();
}

global.Z = {
  swTab: swTab, setF: setF, setDate: setDate, toggleGrp: toggleGrp, toggleUnsaved: toggleUnsaved,
  setDens: setDens, loadMore: loadMore, refreshCur: refreshCur, toggleAll: toggleAll, clearSel: clearSel,
  openSdMode: openSdMode, fsUp: fsUp, openMod: openMod, closeMod: closeMod, modStep: modStep,
  saveOne: saveOne, saveSel: saveSel, dlSel: dlSel, pushSel: pushSel, pushPending: pushPending,
  svStep: svStep, svMarkNext: svMarkNext, svClose: svClose,
  setSaveQuality: setSaveQuality, clearSavedMarks: clearSavedMarks,
  fillMyIp: fillMyIp, saveCfg: saveCfg, loadCfg: loadCfg, eye: eye,
  setLang: setLang, cycleTheme: cycleTheme, T: T, _s: S, _init: init,
  _share: { can: canShareFiles, mode: saveModeName, doShare: doShare }
};

if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', init);
else init();

})(window);
