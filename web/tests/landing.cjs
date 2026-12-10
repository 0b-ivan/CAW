// Browser regression tests for the landing page and the one-shot CUT DECK intro.
const { chromium } = require('playwright');
const assert = require('node:assert/strict');
const crypto = require('node:crypto');
const fs = require('node:fs');

const target = process.env.CAW_SMOKE_URL || 'http://localhost:8080';

async function assertFitsViewport(page) {
  const size = await page.evaluate(() => ({
    width: document.documentElement.scrollWidth,
    height: document.documentElement.scrollHeight,
    viewportWidth: innerWidth,
    viewportHeight: innerHeight,
  }));
  assert.ok(size.width <= size.viewportWidth, 'Landing must not scroll horizontally');
  assert.ok(size.height <= size.viewportHeight, 'Landing should fit without vertical scrolling');
}

async function verifyPhysicalDeck(page) {
  const cards = await page.locator('.cut-deck--small .cut-card').evaluateAll((nodes) =>
    nodes.map((card) => {
      const style = getComputedStyle(card);
      return {
        radius: style.borderRadius,
        background: style.backgroundColor,
        transform: style.transform,
      };
    }));
  assert.equal(cards.length, 3, 'the logo has two card backs and a front card');
  assert.ok(cards.every((card) => card.radius === '5px'), 'cards have subtle paper corners');
  assert.equal(cards[0].background, cards[1].background, 'two light paper backs');
  assert.notEqual(cards[1].background, cards[2].background, 'contrasting black card front');
  assert.notEqual(cards[0].transform, cards[2].transform, 'stacked cards have distinct angles');
  const front = await page.locator('.cut-deck--small .cut-card--w')
    .evaluate((card) => getComputedStyle(card, '::before').content);
  assert.ok(front.includes('C/A/W'), 'the front card carries the CAW mark');
}

async function checkLanding(browser, width, height) {
  const page = await browser.newPage({ viewport: { width, height }, locale: 'de-DE' });
  const errors = [];
  page.on('pageerror', error => errors.push(error.message));
  try {
    await page.goto(target);
    await page.locator('#boot-screen').waitFor({ state: 'visible' });
    await page.getByRole('button', { name: /ÜBERSPRINGEN/ }).click();
    await page.locator('#boot-screen').waitFor({ state: 'hidden' });
    await verifyPhysicalDeck(page);

    await page.getByRole('button', { name: 'DE', exact: true }).click();
    await page.getByText('[ NEUE SESSION ]', { exact: true }).waitFor();
    // The four-step opening guide is visible on every screen size, but
    // its text scrolls only inside the native modal, never the page.
    await page.getByRole('button', { name: '[ ANLEITUNG ]' }).click();
    const guide = page.getByRole('dialog', { name: 'CAW · ANLEITUNG' });
    await guide.waitFor({ state: 'visible' });
    assert.equal(await guide.locator('.guide-steps li').count(), 3);
    assert.equal(await guide.locator('.guide-rules li').count(), 6);
    assert.match(await guide.textContent(), /QR-Code/);
    assert.match(await guide.textContent(), /BIG SCREEN/);
    assert.match(await guide.textContent(), /SPIELREGELN/);
    assert.match(await guide.textContent(), /Juror/);
    assert.match(await guide.textContent(), /7 Handkarten/);
    assert.match(await guide.textContent(), /Rando/);
    assert.doesNotMatch(await guide.textContent(), /localhost|LAN-IP|WLAN|Tunnel|192\.168/i,
      'the online-play guide should not include server setup instructions');
    const guideBounds = await guide.boundingBox();
    assert.ok(guideBounds.y >= 0 && guideBounds.y + guideBounds.height <= height + 1,
      'the guide dialog must fit inside the viewport');
    await page.keyboard.press('Escape');
    await guide.waitFor({ state: 'hidden' });
    assert.equal(await page.getByText('[ NEUE SESSION ]', { exact: true }).isDisabled(), false);
    await page.getByLabel('Session-Code (6 Zeichen)').fill('k7m2qx');
    assert.equal(await page.locator('#code').inputValue(), 'K7M2QX');
    await page.locator('#code').fill('LLLLLL');
    assert.equal(await page.locator('#code').evaluate(input => input.checkValidity()), false);
    await page.getByRole('button', { name: '[ BEITRETEN ]' }).click();
    await page.locator('#status', { hasText: '6 ZEICHEN' }).waitFor();
    // A well-formed code that does not exist is asked for and refused by the server.
    await page.locator('#code').fill('ZZZZZZ');
    await page.getByRole('button', { name: '[ BEITRETEN ]' }).click();
    await page.locator('#status', { hasText: 'SESSION NICHT GEFUNDEN' }).waitFor();
    await page.locator('#code').fill('K7M2QX');

    // The footer shows the changelog version and links to it and to feedback.
    const version = page.locator('footer #version');
    assert.match(await version.textContent(), /^v\d+\.\d+\.\d+$/);
    assert.equal(await version.getAttribute('href'), '/changelog.html');
    assert.match(await version.getAttribute('aria-label'), /^Version \d+\.\d+\.\d+, Änderungen ansehen$/);
    assert.equal(await page.locator('footer a[href="/feedback.html"]').textContent(), 'FEEDBACK');

    await page.getByRole('button', { name: 'EN', exact: true }).click();
    await page.getByText('[ NEW SESSION ]', { exact: true }).waitFor();
    await page.getByRole('button', { name: '[ HOW TO START ]' }).click();
    const englishGuide = page.getByRole('dialog', { name: 'CAW · GUIDE' });
    await englishGuide.waitFor({ state: 'visible' });
    assert.equal(await englishGuide.locator('.guide-steps li').count(), 3);
    assert.equal(await englishGuide.locator('.guide-rules li').count(), 6);
    assert.match(await englishGuide.textContent(), /GAME RULES/);
    assert.match(await englishGuide.textContent(), /judge/);
    assert.match(await englishGuide.textContent(), /7 cards/);
    assert.match(await englishGuide.textContent(), /Rando/);
    assert.doesNotMatch(await englishGuide.textContent(), /localhost|LAN IP|WI-FI|Tunnel|192\.168/i);
    await page.getByRole('button', { name: '[ CLOSE ]' }).click();
    await englishGuide.waitFor({ state: 'hidden' });
    assert.equal(await page.locator('html').getAttribute('lang'), 'en');
    await assertFitsViewport(page);

    for (const control of await page.locator('button, input, footer a').all()) {
      if (!await control.isVisible()) continue;
      const bounds = await control.boundingBox();
      assert.ok(bounds.height >= 48, 'Visible controls must be at least 48px tall');
    }

    await page.getByRole('button', { name: 'DE', exact: true }).focus();
    await page.keyboard.press('Enter');
    assert.equal(await page.locator('html').getAttribute('lang'), 'de');
    await page.reload();
    assert.equal(await page.locator('#boot-screen').isVisible(), false,
      'Intro must not replay on reload within the same browser session');

    if (width === 1280) {
      const beganAt = Date.now();
      await page.getByRole('button', { name: 'CAW-Intro erneut abspielen' }).click();
      await page.locator('#boot-screen').waitFor({ state: 'visible' });
      const motion = await page.locator('#boot-screen').evaluate((element) => {
        const duration = (selector) => getComputedStyle(element.querySelector(selector))
          .transitionDuration.split(',')[0].trim();
        return {
          deck: duration('.boot-logo .cut-deck'),
          slash: duration('.boot-slash'),
          wordmark: duration('.boot-wordmark'),
          shuffled: element.classList.contains('is-shuffling'),
        };
      });
      assert.deepEqual(motion, {
        deck: '0.52s', slash: '0.32s', wordmark: '0.34s', shuffled: false,
      }, 'keep the original motion speed; remove stages instead');
      await page.locator('#boot-screen.has-wordmark').waitFor({ state: 'visible', timeout: 2000 });
      assert.equal(await page.locator('#boot-screen .zoom-card').count(), 0,
        'the full-screen card zoom has been removed');
      await page.locator('#boot-screen').waitFor({ state: 'hidden', timeout: 3000 });
      const elapsed = Date.now() - beganAt;
      assert.ok(elapsed >= 1500 && elapsed < 2800,
        'the shorter intro should use calm transitions, not accelerated motion');
      await assertFitsViewport(page);
    }

    assert.deepEqual(errors, []);
    if (process.env.CAW_SCREENSHOT_DIR) {
      fs.mkdirSync(process.env.CAW_SCREENSHOT_DIR, { recursive: true });
      await page.screenshot({
        path: `${process.env.CAW_SCREENSHOT_DIR}/landing-${width}.png`,
        fullPage: true,
      });
    }
    console.log(`PASS ${width}x${height}: intro, DE/EN, keyboard, physical cards, 48px targets, zero scroll`);
  } finally {
    await page.close();
  }
}

// The footer's info pages render from their text tables and the server's pack list.
async function checkInfoPages(browser) {
  const page = await browser.newPage({ locale: 'de-DE' });
  try {
    await page.goto(`${target}/lizenzen.html`);
    // One row per card source, not per pack, and the CC license links to its text.
    const packTable = page.locator('.info-table').first();
    await packTable.locator('tbody tr').first().waitFor();
    const { packs } = await (await page.request.get(`${target}/api/packs`)).json();
    const sources = new Set(packs.map((pack) => `${pack.rightsHolder}|${pack.license}`));
    assert.equal(await packTable.locator('tbody tr').count(), sources.size);
    const ccLink = packTable.getByRole('link', { name: 'CC BY-NC-SA 2.0' }).first();
    assert.equal(await ccLink.getAttribute('href'), 'https://creativecommons.org/licenses/by-nc-sa/2.0/');
    assert.doesNotMatch(await page.locator('#content').textContent(), /GPL-3\.0-or-later \(Prior99 claim\)/);
    assert.match(await page.locator('.info-table').nth(1).textContent(), /Apache-2\.0/);
    await page.goto(`${target}/datenschutz.html`);
    await page.locator('#content p').nth(4).waitFor();
    assert.match(await page.locator('#content').textContent(), /keine Cookies/);
    assert.match(await page.locator('#content').textContent(), /Art\. 77 DSGVO/);
    await page.goto(`${target}/impressum.html`);
    await page.locator('#content p').first().waitFor();

    // The changelog lists every version; its newest entry is the footer's version.
    await page.goto(target);
    const footerVersion = await page.locator('footer #version').textContent();
    await page.locator('footer #version').click();
    await page.waitForURL(/\/changelog\.html$/);
    await page.locator('#content .info-list').first().waitFor();
    assert.equal(await page.locator('h1').textContent(), 'ÄNDERUNGEN');
    const newest = await page.locator('#content .eyebrow').first().textContent();
    assert.ok(newest.startsWith(`${footerVersion} · `), `${newest} should start with ${footerVersion}`);
    assert.match(await page.locator('#content').textContent(), /v1\.0\.0 · 2026-10-31/);
    // The server reports the image it runs, so a report can name the exact commit.
    assert.match(await page.locator('#content p').first().textContent(), /^Läuft gerade: Version .+, Build \S+\.$/);

    // Feedback is a form on the page itself: no GitHub account, nothing leaves for GitHub.
    await page.goto(`${target}/feedback.html`);
    const bug = page.getByRole('button', { name: '[ FEHLER ]' });
    const idea = page.getByRole('button', { name: '[ IDEE ]' });
    const text = page.getByLabel('Was ist passiert, oder was wünschst du dir?');
    const send = page.getByRole('button', { name: '[ ABSCHICKEN ]' });
    const status = page.locator('#content [role="status"]');
    await text.waitFor();
    assert.equal(await page.locator('#content a[href*="github.com"]').count(), 0);
    assert.equal(await bug.getAttribute('aria-pressed'), 'true');
    for (const control of [bug, idea, send]) assert.ok((await control.boundingBox()).height >= 48);
    assert.match(await page.locator('#content').textContent(), new RegExp(`Version ${footerVersion.slice(1)}`));
    // The note on what is sent is folded, read before sending, and says nothing goes public unreleased.
    const fold = page.locator('#content details.help-toggle');
    assert.equal(await fold.getAttribute('open'), null);
    const help = fold.locator('summary[aria-label="Was mitgeschickt wird und wo es landet"]');
    assert.equal(await help.textContent(), '?');
    assert.ok((await help.boundingBox()).height >= 48);
    await help.click();
    assert.match(await fold.locator('p').textContent(), /Nach Freigabe durch den Betreiber/);
    // The hidden field stays off screen and out of the tab order.
    const trap = page.locator('input[name="website"]');
    assert.equal(await trap.getAttribute('tabindex'), '-1');
    assert.ok((await trap.boundingBox()).x < 0);

    await text.fill('zu kurz');
    await send.click();
    await status.filter({ hasText: 'Bitte 10 bis 4000 Zeichen schreiben.' }).waitFor();

    await idea.click();
    assert.equal(await idea.getAttribute('aria-pressed'), 'true');
    assert.equal(await bug.getAttribute('aria-pressed'), 'false');
    await text.fill('Synthetische Testnachricht aus dem Browsertest.');
    assert.equal(await page.locator('.feedback-counter').textContent(), '47 / 4000 Zeichen');
    const posted = page.waitForRequest((request) => request.url().endsWith('/api/feedback'));
    await send.click();
    const body = JSON.parse((await posted).postData());
    assert.deepEqual(Object.keys(body).sort(), ['browser', 'context', 'kind', 'text', 'version', 'website']);
    assert.match(body.context, /^page: feedback\nviewport: \d+x\d+ @\d+(\.\d+)?x\nlanguage: de\n/);
    assert.equal(body.kind, 'idea');
    assert.equal(body.website, '');
    await status.filter({ hasText: /^Danke, ist angekommen\./ }).waitFor();
    assert.equal(await text.inputValue(), '');
    // Each report gets a status link, remembered on this device only.
    const ticketHref = await status.locator('a').getAttribute('href');
    assert.match(ticketHref, /\/feedback\.html\?t=[0-9a-f]{16}$/);
    const ticket = ticketHref.slice(-16);
    await page.goto(`${target}/feedback.html`);
    await page.getByText('DEINE MELDUNGEN', { exact: true }).waitFor();
    assert.match(await page.locator('#content').textContent(), /eingegangen, wartet auf Freigabe/);

    // Without a list from the issue workflow, both sections are empty.
    await page.route('**/feedback-status.json', (route) => route.fulfill({ status: 404, body: '' }));
    await page.goto(`${target}/feedback.html`);
    await page.getByText('OFFEN (0)', { exact: true }).waitFor();
    await page.getByText('ERLEDIGT (0)', { exact: true }).waitFor();
    // The list shows issue titles and state, linked to GitHub, open first.
    await page.route('**/feedback-status.json', (route) => route.fulfill({
      contentType: 'application/json',
      body: JSON.stringify({ items: [
        { number: 58, kind: 'idea', title: 'Testidee', state: 'open', url: 'https://github.com/0b-ivan/CAW/issues/58' },
        { number: 57, kind: 'bug', title: 'Testfehler', state: 'done', url: 'https://github.com/0b-ivan/CAW/issues/57' },
        { number: 56, kind: 'bug', title: '<b>Spam</b>', state: 'declined', url: 'https://github.com/0b-ivan/CAW/issues/56' },
      ] }),
    }));
    await page.goto(`${target}/feedback.html`);
    await page.getByText('OFFEN (1)', { exact: true }).waitFor();
    await page.getByText('ERLEDIGT (2)', { exact: true }).waitFor();
    // Both lists are folded until tapped.
    assert.equal(await page.getByRole('link', { name: 'Testidee' }).isVisible(), false);
    await page.locator('summary', { hasText: 'OFFEN (1)' }).click();
    assert.equal(await page.getByRole('link', { name: 'Testidee' }).isVisible(), true);
    assert.equal(await page.getByRole('link', { name: 'Testidee' }).getAttribute('href'),
      'https://github.com/0b-ivan/CAW/issues/58');
    assert.match(await page.locator('#content').textContent(), /FEHLER · <b>Spam<\/b> · abgelehnt/);

    // Once the workflow published it, the ticket resolves to its issue, here and via the link.
    // Typing something already open suggests a +1 instead of a new issue.
    await page.route('**/feedback-status.json', (route) => route.fulfill({
      contentType: 'application/json',
      body: JSON.stringify({
        items: [{ number: 58, kind: 'idea', title: 'Testidee Kartenstapel', state: 'open', reports: 3,
                  url: 'https://github.com/0b-ivan/CAW/issues/58' }],
        // The list names tickets by SHA-256 only: a ticket withdraws its report.
        tickets: { [crypto.createHash('sha256').update(ticket).digest('hex')]: 58 },
      }),
    }));
    await page.goto(`${target}/feedback.html?t=${ticket}`);
    await page.getByText('DEINE MELDUNGEN', { exact: true }).waitFor();
    assert.match(await page.locator('#content').textContent(), /IDEE · Testidee Kartenstapel · \+3 · offen/);
    await page.getByLabel('Was ist passiert, oder was wünschst du dir?').fill('Der Kartenstapel ist leer');
    const vote = page.getByRole('button', { name: '[ +1 ]' });
    await vote.waitFor();
    assert.ok((await vote.boundingBox()).height >= 48);
    await page.route('**/api/feedback', (route) => route.fulfill({
      status: 201, contentType: 'application/json', body: '{"ok":true,"ticket":"0123456789abcdef"}',
    }));
    const voted = page.waitForRequest((request) => request.url().endsWith('/api/feedback'));
    await vote.click();
    const voteBody = JSON.parse((await voted).postData());
    assert.deepEqual([voteBody.kind, voteBody.issue, voteBody.text], ['vote', '58', '']);
    await page.getByRole('button', { name: '+1 gezählt' }).waitFor();
    await page.unroute('**/api/feedback');

    // Withdrawing takes two clicks and sends nothing but the ticket.
    await page.route('**/api/feedback/withdraw', (route) => route.fulfill({
      status: 202, contentType: 'application/json', body: '{"ok":true}',
    }));
    const withdraw = page.getByRole('button', { name: '[ ZURÜCKZIEHEN ]' }).first();
    assert.ok((await withdraw.boundingBox()).height >= 48);
    await withdraw.click();
    const withdrawn = page.waitForRequest((request) => request.url().endsWith('/api/feedback/withdraw'));
    await page.getByRole('button', { name: '[ WIRKLICH ZURÜCKZIEHEN ]' }).click();
    assert.deepEqual(JSON.parse((await withdrawn).postData()), { ticket });
    await page.getByText(/^Zurückgezogen\./).waitFor();
    assert.equal(await page.evaluate((own) => localStorage.getItem('caw.feedbackTickets').includes(own), ticket), false);
    await page.unroute('**/api/feedback/withdraw');
    await page.unroute('**/feedback-status.json');

    // A stalled version lookup must not keep the form from appearing.
    await page.route('**/api/version', () => {});
    await page.goto(`${target}/feedback.html`);
    await page.getByRole('button', { name: '[ ABSCHICKEN ]' }).waitFor({ timeout: 4000 });
    await page.unroute('**/api/version');
    console.log('PASS info pages: licenses with packs, privacy, imprint, changelog, feedback');
  } finally {
    await page.close();
  }
}

async function checkReducedMotion(browser) {
  const page = await browser.newPage({ locale: 'en-US' });
  try {
    await page.emulateMedia({ reducedMotion: 'reduce' });
    await page.goto(target);
    assert.equal(await page.locator('#boot-screen').isVisible(), false,
      'Reduced-motion visitors must skip the animation');
    await page.getByRole('button', { name: 'Replay CAW intro' }).click();
    assert.equal(await page.locator('#boot-screen').isVisible(), false);
    await assertFitsViewport(page);
    console.log('PASS reduced motion: intro stays skipped');
  } finally {
    await page.close();
  }
}

(async () => {
  const browser = await chromium.launch({
    headless: true,
    executablePath: process.env.CAW_CHROME_PATH,
  });
  try {
    for (const [width, height] of [[320, 568], [390, 844], [1280, 800]]) {
      await checkLanding(browser, width, height);
    }
    await checkReducedMotion(browser);
    await checkInfoPages(browser);
  } finally {
    await browser.close();
  }
})().catch(error => { console.error(error); process.exitCode = 1; });
