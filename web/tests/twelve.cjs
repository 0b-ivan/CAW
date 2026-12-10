// A full table of twelve: one phone in a real browser, eleven bot sockets, the host and the
// big screen. Checks that lobby, judging (11 answers plus Rando), reveal and final standings
// fit without page scroll on 320x568 / 390x844 phones and on a 16:9 and a 4:3 big screen.
const { chromium } = require('playwright');
const assert = require('node:assert/strict');
const fs = require('node:fs');

const target = process.env.CAW_SMOKE_URL || 'http://localhost:8080';
const wsTarget = target.replace(/^http/, 'ws');
const PHONE_SIZES = [[320, 568], [390, 844]];
const SCREEN_SIZES = [[1920, 1080], [1024, 768]];
// Long names on purpose: 23 bytes is the server's limit.
const BOT_NAMES = ['Bert', 'Cyra', 'Dora Langername-Test', 'Emil', 'Fenja', 'Gero',
  'Hanna Mustermann-Lang', 'Ines', 'Jonas', 'Kira Abcdefghijklmnop', 'Lars'];

async function until(description, check, timeoutMs = 15000) {
  const end = Date.now() + timeoutMs;
  while (Date.now() < end) {
    const result = await check();
    if (result) return result;
    await new Promise((resolve) => setTimeout(resolve, 25));
  }
  throw new Error(`timed out waiting for: ${description}`);
}

// A bot phone: a bare WebSocket that keeps its newest state and ticket.
async function bot(code, name) {
  const tab = { state: null, token: null };
  tab.ws = new WebSocket(`${wsTarget}/ws/${code}`);
  tab.ws.onmessage = (event) => {
    const frame = JSON.parse(event.data);
    if (frame.type === 'welcome') tab.token = frame.token;
    if (frame.type === 'state') tab.state = frame;
  };
  await until('bot socket open', () => tab.ws.readyState === WebSocket.OPEN);
  tab.ws.send(JSON.stringify({ type: 'join', name }));
  await until(`${name} seated`, () => tab.token && tab.state);
  tab.submit = () => tab.ws.send(JSON.stringify({ type: 'submit', token: tab.token,
    revision: tab.state.me.revision, slots: [...Array(tab.state.pick).keys()] }));
  return tab;
}

async function openPage(browser, viewport) {
  const context = await browser.newContext({ viewport, locale: 'de-DE' });
  await context.addInitScript(() => sessionStorage.setItem('caw.intro.seen', '1'));
  const page = await context.newPage();
  page.errors = [];
  page.on('pageerror', (error) => page.errors.push(error.message));
  return page;
}

async function shot(page, name) {
  if (!process.env.CAW_SCREENSHOT_DIR) return;
  fs.mkdirSync(process.env.CAW_SCREENSHOT_DIR, { recursive: true });
  await page.screenshot({ path: `${process.env.CAW_SCREENSHOT_DIR}/twelve-${name}.png` });
}

// No page scroll in either direction, the action reachable, and at the sizes in `allAt`
// every one of the twelve rows visible without scrolling the list itself.
async function checkPhone(page, label, list, action, allAt = [320, 390]) {
  for (const [width, height] of PHONE_SIZES) {
    await page.setViewportSize({ width, height });
    await page.waitForTimeout(50);
    await shot(page, `${label}-${width}`);
    const size = await page.evaluate(() => ({
      width: document.documentElement.scrollWidth, height: document.documentElement.scrollHeight,
    }));
    assert.ok(size.width <= width, `${label} ${width}x${height}: horizontal scroll`);
    assert.ok(size.height <= height, `${label} ${width}x${height}: the page scrolls vertically`);
    assert.equal(await page.locator(`${list} li`).count(), 12, `${label}: all twelve players listed`);
    if (allAt.includes(width)) {
      const hidden = await page.locator(list).evaluate((element) => {
        const box = element.getBoundingClientRect();
        return [...element.children].filter((row) => {
          const rect = row.getBoundingClientRect();
          return rect.top < box.top - 0.5 || rect.bottom > box.bottom + 0.5 || rect.bottom > innerHeight + 0.5;
        }).length;
      });
      assert.equal(hidden, 0, `${label} ${width}x${height}: ${hidden} player rows need scrolling`);
    }
    if (action) {
      const box = await page.locator(action).boundingBox();
      assert.ok(box && box.y + box.height <= height + 0.5, `${label} ${width}x${height}: ${action} off screen`);
    }
  }
}

// The big screen fits without scrolling and no fitted text is cut.
async function checkScreen(page, view, label) {
  await page.locator(`#screen-${view}`).waitFor({ state: 'visible', timeout: 10000 });
  for (const [width, height] of SCREEN_SIZES) {
    await page.setViewportSize({ width, height });
    await page.waitForTimeout(100);
    await shot(page, `screen-${label}-${width}`);
    const size = await page.evaluate(() => ({
      width: document.documentElement.scrollWidth,
      height: document.documentElement.scrollHeight,
      cut: [...document.querySelectorAll('.screen-view:not([hidden]) .fit')]
        .filter((box) => box.scrollHeight > box.clientHeight + 1).length,
      // Every list entry must be inside the window, not clipped by overflow: hidden.
      hiddenRows: [...document.querySelectorAll('.screen-view:not([hidden]) li')]
        .filter((row) => row.getBoundingClientRect().bottom > innerHeight + 0.5).length,
    }));
    assert.ok(size.width <= width && size.height <= height, `screen ${label} ${width}x${height}: scrolls`);
    assert.equal(size.cut, 0, `screen ${label} ${width}x${height}: text does not fit`);
    assert.equal(size.hiddenRows, 0, `screen ${label} ${width}x${height}: rows below the window`);
  }
}

async function run(browser) {
  const host = await openPage(browser, { width: 390, height: 844 });
  await host.goto(target);
  await host.getByRole('button', { name: '[ NEUE SESSION ]' }).click();
  await host.waitForURL(/\/s\/[A-HJKMNP-Z2-9]{6}$/);
  const code = host.url().split('/').pop();
  // A real host enters the LAN address once; then the address editor folds away.
  await host.locator('#invite-address').fill('http://192.168.50.77:8080');
  await host.locator('#invite-address').press('Tab');
  await host.locator('#lobby-qr svg').waitFor();

  // The browser phone joins first: seat 0, so it is the first Juror.
  const phone = await openPage(browser, { width: 390, height: 844 });
  await phone.goto(`${target}/s/${code}`);
  await phone.getByLabel('DEIN NAME').fill('Ada');
  await phone.getByRole('button', { name: '[ BEITRETEN ]' }).click();
  await phone.locator('#view-lobby').waitFor({ state: 'visible' });

  const screen = await openPage(browser, { width: 1920, height: 1080 });
  await screen.goto(`${target}/s/${code}/screen`);
  await screen.locator('#screen-code', { hasText: code }).waitFor();

  const bots = [];
  for (const name of BOT_NAMES) bots.push(await bot(code, name));
  await phone.locator('#lobby-players li').nth(11).waitFor();
  await checkPhone(phone, 'lobby', '#lobby-players', null);
  // The host's 320 px lobby also holds the invite; there the list scrolls inside.
  await checkPhone(host, 'lobby-host', '#lobby-players', '#start-button', [390]);
  await checkScreen(screen, 'lobby', 'lobby');
  assert.equal(await screen.locator('#screen-players li').count(), 12);

  await host.setViewportSize({ width: 390, height: 844 });
  await host.locator('#start-button').click();
  await until('bots playing', () => bots.every((b) => b.state.phase === 'playing'));
  for (const b of bots) b.submit();

  await phone.locator('#view-judge').waitFor({ state: 'visible', timeout: 10000 });
  assert.equal(await phone.locator('#judge-list li').count(), 12, 'eleven answers plus Rando');
  await checkScreen(screen, 'judging', 'judging');
  assert.equal(await screen.locator('#screen-plays li').count(), 12);
  await shot(phone, 'judge-390');

  await phone.locator('#judge-list li').first().click();
  await phone.locator('#judge-button').click();
  await phone.locator('#view-reveal').waitFor({ state: 'visible' });
  // The winning sentence comes first; on 320 px the scores may scroll inside.
  await checkPhone(phone, 'reveal', '#reveal-scores', null, [390]);
  await checkScreen(screen, 'reveal', 'reveal');

  // END GAME asks for a second tap.
  await host.locator('#menu-button').click();
  const end = host.locator('.menu-row', { hasText: 'SPIEL BEENDEN' }).first();
  await end.click();
  await end.click();
  await phone.locator('#view-finished').waitFor({ state: 'visible', timeout: 10000 });
  await checkPhone(phone, 'finished', '#finished-bars', null);
  await checkScreen(screen, 'finished', 'finished');

  for (const page of [host, phone, screen]) assert.deepEqual(page.errors, [], 'no page errors');
  for (const b of bots) b.ws.close();
}

(async () => {
  const browser = await chromium.launch({ headless: true, executablePath: process.env.CAW_CHROME_PATH });
  try {
    await run(browser);
    console.log('PASS twelve players: lobby, judging with 12 plays, reveal and standings fit on ' +
      '320x568 / 390x844 phones and 1920x1080 / 1024x768 big screens');
  } finally {
    await browser.close();
  }
})().catch((error) => {
  console.error(error);
  process.exitCode = 1;
});
