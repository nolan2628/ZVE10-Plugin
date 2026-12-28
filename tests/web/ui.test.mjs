/* Browser tests for the wireless-share page.
 *
 * The page under test is the real artifact: tests/web/dump_share_page.c is compiled
 * against include/zvp_share_web.h with the same -DZVP_LANG_* flag the firmware uses,
 * so a regression in the generator, in the i18n macros or in the C escaping fails here.
 *
 *   node --test tests/web/ui.test.mjs
 */
import { test, before, after, describe } from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { createRequire } from 'node:module';
import { startMock } from './mock_camera.mjs';

// Resolve through CJS so a globally installed Playwright (NODE_PATH, or the one that
// ships with the dev container) works as well as a local `npm i -D playwright`.
const { chromium, devices } = createRequire(import.meta.url)('playwright');

const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(HERE, '..', '..');
const TMP = fs.mkdtempSync(path.join(os.tmpdir(), 'zvp-web-'));
const SHOTS = process.env.ZVP_SHOT_DIR || path.join(TMP, 'shots');
const CC = process.env.CC || 'gcc';

const CJK = /[\u4e00-\u9fff]/;
const THAI = /[\u0e00-\u0e7f]/;
const KANA = /[\u3040-\u30ff]/;

const pages = new Map();
function pageFor(lang) {
  if (pages.has(lang)) return pages.get(lang);
  const bin = path.join(TMP, 'dump_' + lang);
  const defs = lang === 'zh' ? [] : ['-DZVP_LANG_' + lang.toUpperCase() + '=1'];
  execFileSync(CC, ['-std=c11', '-Wall', '-Wextra', '-Werror', '-I', path.join(ROOT, 'include'),
    ...defs, path.join(HERE, 'dump_share_page.c'), '-o', bin], { stdio: 'pipe' });
  const html = execFileSync(bin, { maxBuffer: 8 << 20 }).toString('utf8');
  pages.set(lang, html);
  return html;
}

let browser;
let fixtures;
const OPEN = new Set();   // contexts/servers still up, so a failing test cannot hang node

before(async () => {
  fixtures = path.join(TMP, 'fixtures');
  execFileSync('python3', [path.join(HERE, 'make_fixtures.py'), fixtures], { stdio: 'pipe' });
  fs.mkdirSync(SHOTS, { recursive: true });
  browser = await chromium.launch();
}, { timeout: 180000 });

after(async () => {
  for (const t of Array.from(OPEN)) await t.close().catch(() => {});
  if (browser) await browser.close();
});

/** Open the page for `lang` against a fresh mock server. */
async function open(lang, opts = {}) {
  const mock = await startMock({ pageHtml: pageFor(lang), fixturesDir: fixtures });
  const ctx = await browser.newContext(Object.assign(
    { acceptDownloads: true }, opts.device || {}));
  if (opts.initScript) await ctx.addInitScript(opts.initScript);
  const page = await ctx.newPage();
  const errors = [];
  page.on('pageerror', (e) => errors.push(String(e)));
  await page.goto('http://127.0.0.1:' + mock.port + (opts.query || ''));
  await page.waitForSelector('.item', { timeout: 15000 });
  const handle = { page, ctx, mock, errors };
  handle.close = async () => {
    OPEN.delete(handle);
    await ctx.close();
    await new Promise((r) => mock.server.close(r));
    assert.deepEqual(errors, [], 'page errors: ' + errors.join(' | '));
  };
  OPEN.add(handle);
  return handle;
}

const visibleText = (page) => page.evaluate(() => {
  const walk = (el, out) => {
    for (const n of el.childNodes) {
      if (n.nodeType === 3) {
        const p = n.parentElement;
        if (p && getComputedStyle(p).display !== 'none' && n.textContent.trim()) out.push(n.textContent.trim());
      } else if (n.nodeType === 1 && getComputedStyle(n).display !== 'none') {
        walk(n, out);
      }
    }
    return out;
  };
  const out = walk(document.body, []);
  document.querySelectorAll('input[placeholder]').forEach((i) => out.push(i.placeholder));
  return out.join('\n');
});

/* ------------------------------------------------------------------ i18n */
describe('i18n (issue #185)', () => {
  test('Vietnamese build serves a Vietnamese page, no Chinese left', async () => {
    const t = await open('vi');
    assert.equal(await t.page.getAttribute('html', 'lang'), 'vi');
    assert.equal(await t.page.title(), 'ZV-E10 Chia sẻ không dây');
    assert.equal(await t.page.textContent('#t-gal'), 'Thư viện');
    assert.equal(await t.page.textContent('#btn-refresh'), 'Làm mới');
    const txt = await visibleText(t.page);
    assert.ok(!CJK.test(txt), 'Chinese text leaked into the vi build: ' +
      (txt.match(new RegExp('.{0,24}' + CJK.source + '.{0,24}')) || [''])[0]);
    assert.ok(txt.includes('Chưa lưu'));
    await t.page.screenshot({ path: path.join(SHOTS, 'vi-gallery.png'), fullPage: false });
    await t.close();
  });

  test('settings tab is Vietnamese too', async () => {
    const t = await open('vi');
    await t.page.click('#t-cfg');
    await t.page.waitForSelector('#v-cfg.on');
    const txt = await visibleText(t.page);
    assert.ok(!CJK.test(txt), 'Chinese text in the vi settings tab');
    assert.ok(txt.includes('Mật khẩu điểm phát (từ 8 ký tự)'));
    assert.ok(txt.includes('Wi-Fi nhà hoặc studio của bạn'), 'placeholder not translated');
    await t.page.screenshot({ path: path.join(SHOTS, 'vi-settings.png') });
    await t.close();
  });

  test('default build is still Chinese', async () => {
    const t = await open('zh');
    assert.equal(await t.page.getAttribute('html', 'lang'), 'zh-CN');
    assert.equal(await t.page.textContent('#t-gal'), '相册');
    await t.close();
  });

  test('en / ja / th / id / tw builds each render their own language', async () => {
    const want = {
      en: ['Gallery', null], id: ['Galeri', null], tw: ['相簿', null],
      ja: ['アルバム', KANA], th: ['อัลบั้ม', THAI],
    };
    for (const [lang, [label, script]] of Object.entries(want)) {
      const t = await open(lang);
      assert.equal(await t.page.textContent('#t-gal'), label, lang);
      if (script) assert.ok(script.test(await visibleText(t.page)), lang + ' script missing');
      await t.close();
    }
  });

  test('language picker switches at runtime and is remembered', async () => {
    const t = await open('vi');
    const opts = await t.page.$$eval('#lang-sel option', (o) => o.map((x) => x.value));
    assert.deepEqual(opts.sort(), ['en', 'vi'], 'vi build should embed vi + en');
    await t.page.selectOption('#lang-sel', 'en');
    assert.equal(await t.page.textContent('#t-gal'), 'Gallery');
    assert.equal(await t.page.getAttribute('html', 'lang'), 'en');
    await t.page.reload();
    await t.page.waitForSelector('.item');
    assert.equal(await t.page.textContent('#t-gal'), 'Gallery', 'choice not persisted');
    await t.close();
  });

  test('?lang= overrides the stored choice', async () => {
    const t = await open('vi', { query: '/?lang=en' });
    assert.equal(await t.page.textContent('#t-gal'), 'Gallery');
    await t.close();
  });

  test('ZVP_SHARE_WEB_ALL_LANGS embeds all seven dictionaries', async () => {
    const bin = path.join(TMP, 'dump_all');
    execFileSync(CC, ['-std=c11', '-Wall', '-Wextra', '-Werror', '-I', path.join(ROOT, 'include'),
      '-DZVP_LANG_VI=1', '-DZVP_SHARE_WEB_ALL_LANGS=1',
      path.join(HERE, 'dump_share_page.c'), '-o', bin], { stdio: 'pipe' });
    const html = execFileSync(bin, { maxBuffer: 8 << 20 }).toString('utf8');
    const mock = await startMock({ pageHtml: html, fixturesDir: fixtures });
    const ctx = await browser.newContext();
    const page = await ctx.newPage();
    await page.goto('http://127.0.0.1:' + mock.port);
    await page.waitForSelector('.item');
    const opts = await page.$$eval('#lang-sel option', (o) => o.map((x) => x.value));
    assert.deepEqual(opts.sort(), ['en', 'id', 'ja', 'th', 'tw', 'vi', 'zh']);
    await ctx.close();
    await new Promise((r) => mock.server.close(r));
  });
});

/* --------------------------------------------------------------- gallery */
describe('gallery', () => {
  test('counts, kind filters and date filter', async () => {
    const t = await open('vi');
    assert.equal(await t.page.textContent('#n-all'), '24');
    assert.equal(await t.page.textContent('#n-jpg'), '18');
    assert.equal(await t.page.textContent('#n-arw'), '3');
    assert.equal(await t.page.textContent('#n-mp4'), '3');

    await t.page.click('#c-arw');
    await t.page.waitForFunction(() => document.querySelectorAll('.item').length === 3);
    assert.equal(await t.page.$$eval('.badge', (b) => b.every((x) => x.textContent === 'arw')), true);

    await t.page.click('#c-all');
    await t.page.waitForFunction(() => document.querySelectorAll('.item').length === 24);
    await t.page.selectOption('#date-sel', '2026-12-25');
    await t.page.waitForFunction(() => document.querySelectorAll('.item').length === 8);
    await t.close();
  });

  test('date grouping, day counts and "select day"', async () => {
    const t = await open('vi');
    const heads = await t.page.$$eval('.dgrp-hd', (h) => h.map((x) => x.textContent));
    assert.equal(heads.length, 3, 'three shooting days');
    assert.ok(heads[0].includes('2026-12-26'));
    assert.ok(heads[0].includes('8 tệp'));

    await t.page.click('.dgrp-hd .dgrp-sel');
    assert.equal(await t.page.textContent('#sel-cnt'), 'Đã chọn 8');

    await t.page.click('#btn-grp');
    assert.equal(await t.page.$$eval('.dgrp-hd', (h) => h.length), 0, 'flat list has no headers');
    assert.equal(await t.page.textContent('#btn-grp'), 'Danh sách phẳng');
    await t.close();
  });

  test('select all / clear and density switch', async () => {
    const t = await open('vi');
    await t.page.click('#btn-all');
    assert.equal(await t.page.textContent('#sel-cnt'), 'Đã chọn 24');
    assert.equal(await t.page.textContent('#btn-all'), 'Bỏ chọn hết');
    await t.page.click('#btn-all');
    assert.equal(await t.page.$eval('#dock', (d) => d.className), 'dock');

    await t.page.click('[data-d="s"]');
    assert.ok(await t.page.$eval('.grid', (g) => g.className.includes('s')));
    await t.page.reload();
    await t.page.waitForSelector('.item');
    assert.ok(await t.page.$eval('.grid', (g) => g.className.includes('s')), 'density not persisted');
    await t.close();
  });

  test('lightbox opens, steps and closes', async () => {
    const t = await open('vi');
    // The newest day ends with an MP4, so the first card is the video.
    await t.page.click('.item .twrap');
    await t.page.waitForSelector('#mod.on');
    const first = await t.page.textContent('#mod-name');
    assert.ok(first.includes('.MP4'), first);
    assert.ok(await t.page.isDisabled('#mod-prev'), 'no previous item for the first card');
    assert.equal(await t.page.textContent('#mod-dl'), 'Tải video');
    assert.ok(await t.page.isHidden('#mod-save'), 'a video cannot go straight to Photos');

    await t.page.click('#mod-next');
    await t.page.click('#mod-next');                       // skip the ARW
    const third = await t.page.textContent('#mod-name');
    assert.ok(third.includes('.JPG'), third);
    assert.notEqual(third, first);
    assert.equal(await t.page.textContent('#mod-dl'), 'Tải ảnh gốc');
    assert.ok(await t.page.isVisible('#mod-save'));
    assert.ok(!(await t.page.isDisabled('#mod-prev')));
    await t.page.screenshot({ path: path.join(SHOTS, 'vi-lightbox.png') });
    await t.page.keyboard.press('Escape');
    await t.page.waitForSelector('#mod.on', { state: 'detached' }).catch(() => {});
    assert.equal(await t.page.$eval('#mod', (m) => m.className), 'modal');
    await t.close();
  });

  test('refresh rescans the card', async () => {
    const t = await open('vi');
    await t.page.click('#btn-refresh');
    await t.page.waitForFunction(() => document.querySelectorAll('.item').length === 24);
    assert.equal(t.mock.stats.scans, 1);
    await t.close();
  });
});

/* ------------------------------------------------------- save to Photos */
describe('save to Photos (issue #179)', () => {
  const iPhone = devices['iPhone 13'];

  test('iOS without the share sheet gets the long-press assistant', async () => {
    const t = await open('vi', { device: iPhone });
    assert.equal(await t.page.evaluate(() => Z._share.mode()), 'ios');

    await t.page.click('.dgrp-hd .dgrp-sel');          // 8 files of the newest day
    await t.page.click('.dock .btn.pri');               // "Lưu vào Ảnh"
    await t.page.waitForSelector('.saver.on');
    // 6 JPG + 1 ARW + 1 MP4 that day -> only the 6 photos enter the assistant
    assert.equal(await t.page.textContent('#sv-prog'), '1 / 6');
    const hint = await t.page.textContent('#sv-hint');
    assert.ok(hint.includes('Add to Photos'), hint);
    const src = await t.page.getAttribute('#sv-img', 'src');
    assert.ok(src.startsWith('/api/file?'), 'assistant must show the original file, got ' + src);
    await t.page.screenshot({ path: path.join(SHOTS, 'ios-saver.png') });

    for (let i = 0; i < 6; i++) await t.page.click('#sv-next');
    await t.page.waitForSelector('.saver.on', { state: 'hidden' });
    assert.equal(await t.page.$$eval('.svd', (s) => s.length), 6, 'saved badges');

    await t.page.click('#btn-unsaved');
    await t.page.waitForFunction(() => document.querySelectorAll('.item').length === 18);
    const stored = await t.page.evaluate(() => JSON.parse(localStorage.getItem('zvp.saved')).length);
    assert.equal(stored, 6);
    await t.close();
  });

  test('saved marks survive a reload and can be cleared', async () => {
    const t = await open('vi', { device: iPhone });
    await t.page.click('.item[data-kind="jpg"] .chk');
    await t.page.click('.dock .btn.pri');
    await t.page.waitForSelector('.saver.on');
    await t.page.click('#sv-next');
    await t.page.waitForSelector('.saver.on', { state: 'hidden' });
    await t.page.reload();
    await t.page.waitForSelector('.item');
    assert.equal(await t.page.$$eval('.svd', (s) => s.length), 1);
    await t.page.click('#t-cfg');
    await t.page.click('#v-cfg .card:nth-of-type(3) .btn.wide');
    await t.page.click('#t-gal');
    assert.equal(await t.page.$$eval('.svd', (s) => s.length), 0);
    await t.close();
  });

  test('share sheet path hands every selected file to navigator.share', async () => {
    const t = await open('vi', {
      device: iPhone,
      initScript: () => {
        window.__shared = null;
        navigator.canShare = (d) => !!(d && d.files && d.files.length);
        navigator.share = (d) => {
          window.__shared = d.files.map((f) => ({ name: f.name, type: f.type, size: f.size }));
          return Promise.resolve();
        };
      },
    });
    assert.equal(await t.page.evaluate(() => Z._share.mode()), 'share');
    await t.page.click('.dgrp-hd .dgrp-sel');
    await t.page.click('.dock .btn.pri');
    await t.page.waitForSelector('#toast.on button');
    assert.ok((await t.page.textContent('#toast')).includes('7'), 'ARW is not offered to Photos');
    await t.page.click('#toast button');
    await t.page.waitForFunction(() => window.__shared !== null);
    const shared = await t.page.evaluate(() => window.__shared);
    assert.equal(shared.length, 7, 'the 6 JPG + 1 MP4 of that day, not the ARW');
    assert.ok(shared.every((f) => f.size > 0), 'files must carry real bytes');
    assert.ok(shared.some((f) => f.type === 'image/jpeg'));
    assert.ok(shared.some((f) => f.type === 'video/mp4'));
    assert.equal(await t.page.$$eval('.svd', (s) => s.length), 7);
    await t.close();
  });

  test('desktop falls back to a plain download of the photos', async () => {
    const t = await open('vi');
    assert.equal(await t.page.evaluate(() => Z._share.mode()), 'download');
    await t.page.click('.item[data-kind="jpg"] .chk');
    const dl = t.page.waitForEvent('download', { timeout: 15000 });
    await t.page.click('.dock .btn.pri');
    const d = await dl;
    assert.ok(/\.JPG$/.test(d.suggestedFilename()), d.suggestedFilename());
    await t.close();
  });

  test('preview quality switches the assistant to the small image', async () => {
    const t = await open('vi', { device: iPhone });
    await t.page.click('#t-cfg');
    await t.page.selectOption('#save_quality', 'prev');
    await t.page.click('#t-gal');
    await t.page.click('.item[data-kind="jpg"] .chk');
    await t.page.click('.dock .btn.pri');
    await t.page.waitForSelector('.saver.on');
    assert.ok((await t.page.getAttribute('#sv-img', 'src')).includes('preview=1'));
    await t.close();
  });

  test('an oversized share batch is refused instead of exhausting memory', async () => {
    const t = await open('vi', {
      device: iPhone,
      initScript: () => {
        navigator.canShare = (d) => !!(d && d.files && d.files.length);
        navigator.share = () => Promise.resolve();
      },
    });
    // Pretend every file is 100 MB: the day's 8 files blow past the 350 MB cap.
    await t.page.evaluate(() => { Z._s.items.forEach((it) => { it.size = 100 * 1048576; }); });
    await t.page.click('.dgrp-hd .dgrp-sel');
    await t.page.click('.dock .btn.pri');
    await t.page.waitForFunction(() => document.getElementById('toast').textContent.includes('MB'));
    assert.ok((await t.page.textContent('#toast')).includes('700'));
    assert.equal(await t.page.$eval('#busy', (b) => b.className), 'busy', 'nothing was fetched');
    await t.close();
  });

  test('selecting only an ARW explains that it cannot go to Photos', async () => {
    const t = await open('vi', { device: iPhone });
    await t.page.click('#c-arw');
    await t.page.waitForFunction(() => document.querySelectorAll('.item').length === 3);
    await t.page.click('.item .chk');
    const dl = t.page.waitForEvent('download', { timeout: 15000 });
    await t.page.click('.dock .btn.pri');
    assert.ok((await t.page.textContent('#toast')).includes('JPG'));
    assert.equal(await t.page.$eval('#saver', (s) => s.className), 'saver', 'no assistant for ARW');
    await (await dl).suggestedFilename();
    await t.close();
  });
});

/* ------------------------------------------------------------- sd browser */
describe('SD card browser', () => {
  test('walks into DCIM and back out', async () => {
    const t = await open('vi');
    await t.page.click('#c-sd');
    await t.page.waitForSelector('.fsrow');
    assert.ok((await t.page.textContent('#fs-path')).includes('A:/'));
    assert.ok(await t.page.isDisabled('#fs-up'));
    await t.page.click('.fsrow:has-text("DCIM")');
    await t.page.waitForFunction(() => document.getElementById('fs-path').textContent === 'A:/DCIM');
    await t.page.click('.fsrow:has-text("100MSDCF")');
    await t.page.waitForFunction(() => document.querySelectorAll('.fsrow').length === 24);
    assert.equal(await t.page.textContent('.fsrow a.btn'), 'Tải');
    await t.page.click('#btn-all');
    assert.equal(await t.page.textContent('#sel-cnt'), 'Đã chọn 24');
    await t.page.screenshot({ path: path.join(SHOTS, 'vi-sdcard.png') });
    await t.page.click('#fs-up');
    await t.page.waitForFunction(() => document.getElementById('fs-path').textContent === 'A:/DCIM');
    await t.close();
  });
});

/* ---------------------------------------------------------------- config */
describe('settings', () => {
  test('loads, validates and saves the camera config', async () => {
    const t = await open('vi');
    await t.page.click('#t-cfg');
    await t.page.waitForFunction(() => document.getElementById('ap_ssid').value === 'ZVE10-AP');

    await t.page.fill('#ap_pass', 'short');
    await t.page.click('.cfg-foot .btn.pri');
    assert.ok((await t.page.textContent('#toast')).includes('8 ký tự'));
    assert.equal(t.mock.stats.configPosts.length, 0, 'invalid config must not be posted');

    await t.page.fill('#ap_pass', 'longenough1');
    await t.page.fill('#sta_ssid', 'Studio-5G');
    await t.page.check('#ftp_enabled');
    await t.page.click('.cfg-foot .btn.pri');
    await t.page.waitForFunction(() => document.getElementById('toast').textContent.includes('share.ini'));
    const posted = t.mock.stats.configPosts.at(-1);
    assert.equal(posted.ap_pass, 'longenough1');
    assert.equal(posted.sta_ssid, 'Studio-5G');
    assert.equal(posted.ftp_enabled, 1);
    assert.equal(t.mock.stats.applyWifi, 0);

    await t.page.click('.cfg-foot .btn.ok');
    await t.page.waitForFunction(() => window.__applied === undefined);
    await new Promise((r) => setTimeout(r, 300));
    assert.equal(t.mock.stats.applyWifi, 1, 'save+restart must call /api/apply_wifi');
    await t.close();
  });

  test('"use my IP" fills the FTP url and the password eye works', async () => {
    const t = await open('vi');
    await t.page.click('#t-cfg');
    await t.page.click('text=Điền IP máy tôi');
    await t.page.waitForFunction(() => document.getElementById('ftp_url').value.length > 0);
    assert.equal(await t.page.inputValue('#ftp_url'), 'ftp://192.168.122.57:2121');

    assert.equal(await t.page.getAttribute('#ap_pass', 'type'), 'password');
    await t.page.click('#ap_pass + .eye, .pw:has(#ap_pass) .eye');
    assert.equal(await t.page.getAttribute('#ap_pass', 'type'), 'text');
    await t.close();
  });

  test('FTP push needs a server address first, then queues the selection', async () => {
    const t = await open('vi');
    await t.page.click('.item[data-kind="jpg"] .chk');
    await t.page.click('.dock .btn.ok');
    await t.page.waitForFunction(() => document.getElementById('toast').className.includes('on'));
    assert.equal(t.mock.stats.pushes.length, 0);

    t.mock.setConfig({ ftp_url: 'ftp://192.168.122.57:2121' });
    await t.page.click('.dock .btn.ok');
    await t.page.waitForFunction(() => document.getElementById('sel-cnt').textContent.includes('0'));
    assert.equal(t.mock.stats.pushes.length, 1);
    assert.equal(t.mock.stats.pushes[0].length, 1);
    await t.close();
  });

  test('theme toggle cycles and persists', async () => {
    const t = await open('vi');
    assert.equal(await t.page.getAttribute('html', 'data-theme'), 'auto');
    await t.page.click('#btn-theme');
    assert.equal(await t.page.getAttribute('html', 'data-theme'), 'dark');
    await t.page.click('#btn-theme');
    assert.equal(await t.page.getAttribute('html', 'data-theme'), 'light');
    await t.page.screenshot({ path: path.join(SHOTS, 'vi-light.png') });
    await t.page.reload();
    await t.page.waitForSelector('.item');
    assert.equal(await t.page.getAttribute('html', 'data-theme'), 'light');
    await t.close();
  });
});

/* ------------------------------------------------------------- resilience */
describe('resilience', () => {
  test('status line reports the camera state', async () => {
    const t = await open('vi');
    await t.page.waitForFunction(() => document.getElementById('statline').textContent.includes('192.168.122.1'));
    const s = await t.page.textContent('#statline');
    assert.ok(s.includes('Đang chạy'));
    assert.ok(s.includes('24 tệp'));
    await t.close();
  });

  test('loading a second page appends to the grid instead of rebuilding it', async () => {
    const mock = await startMock({ pageHtml: pageFor('vi'), fixturesDir: fixtures });
    const ctx = await browser.newContext();
    const page = await ctx.newPage();
    const TOTAL = 120;
    await page.route('**/api/media*', (r) => {
      const u = new URL(r.request().url());
      const off = +(u.searchParams.get('offset') || 0);
      const lim = +(u.searchParams.get('limit') || 48);
      const items = [];
      for (let i = off; i < Math.min(off + lim, TOTAL); i++) {
        items.push({
          path: 'A:/DCIM/100MSDCF/DSC' + String(i).padStart(5, '0') + '.JPG',
          name: 'DSC' + String(i).padStart(5, '0') + '.JPG',
          folder: '100MSDCF', kind: 'jpg', size: 4e6, date: '2024-05-01', time: '10:00:00',
        });
      }
      r.fulfill({
        status: 200, contentType: 'application/json',
        body: JSON.stringify({
          total: TOTAL, jpg: TOTAL, arw: 0, mp4: 0, filtered: TOTAL,
          dates: ['2024-05-01'], items,
        }),
      });
    });
    await page.goto('http://127.0.0.1:' + mock.port);
    await page.waitForSelector('.item');
    assert.equal(await page.$$eval('.item', (n) => n.length), 48);
    assert.ok((await page.textContent('#btn-more')).includes('48/120'));

    // Tag a rendered card: if the second page rebuilt the grid, the tag is gone.
    await page.$eval('.item', (el) => el.setAttribute('data-probe', '1'));
    await page.click('#btn-more');
    await page.waitForFunction(() => document.querySelectorAll('.item').length === 96);
    assert.equal(await page.$eval('.item', (el) => el.getAttribute('data-probe')), '1');
    assert.equal(await page.$$eval('.dgrp-hd', (n) => n.length), 1, 'one day header, not one per page');
    assert.ok((await page.textContent('.dgrp-hd small')).includes('96'));

    await page.click('#btn-more');
    await page.waitForFunction(() => document.querySelectorAll('.item').length === 120);
    assert.equal(await page.$eval('#btn-more', (b) => b.style.display), 'none');
    assert.notEqual(await page.$eval('#endline', (b) => b.style.display), 'none');
    await ctx.close();
    await new Promise((r) => mock.server.close(r));
  });

  test('an empty card shows the empty-state message, not a blank grid', async () => {
    const mock = await startMock({ pageHtml: pageFor('vi'), fixturesDir: fixtures });
    const ctx = await browser.newContext();
    const page = await ctx.newPage();
    await page.route('**/api/media*', (r) => r.fulfill({
      status: 200, contentType: 'application/json',
      body: JSON.stringify({ total: 0, jpg: 0, arw: 0, mp4: 0, filtered: 0, dates: [], items: [] }),
    }));
    await page.goto('http://127.0.0.1:' + mock.port);
    await page.waitForSelector('.empty');
    assert.equal(await page.textContent('.empty'), 'Chưa có tệp nào trong mục này.');
    await ctx.close();
    await new Promise((r) => mock.server.close(r));
  });

  test('an API failure shows a message instead of a blank page', async () => {
    const t = await open('vi');
    await t.page.route('**/api/media*', (r) => r.abort());
    await t.page.click('#c-jpg');
    await t.page.waitForFunction(() => document.getElementById('toast').textContent.includes('Wi-Fi'));
    await t.close();
  });

  test('an unreadable SD folder reports the server error', async () => {
    const t = await open('vi');
    await t.page.click('#c-sd');
    await t.page.waitForSelector('.fsrow');
    await t.page.route('**/api/fs*', (r) => r.fulfill({
      status: 404, contentType: 'application/json',
      body: JSON.stringify({ ok: false, err: 'list failed (-2)' }),
    }));
    await t.page.click('.fsrow:has-text("DCIM")');
    await t.page.waitForFunction(() => document.getElementById('toast').textContent.includes('list failed'));
    await t.close();
  });
});
