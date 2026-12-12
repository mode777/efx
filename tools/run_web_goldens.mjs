#!/usr/bin/env node
/*
 * Emscripten golden-image driver (ADR 0020 / design D9):
 *  - serves the capture build over http,
 *  - loads player_web_golden.js in pinned headless Chrome (SwiftShader WebGL),
 *  - for each golden scene: loads it, waits for the capture frame (2 by
 *    default, selected by ?frame=), pulls the MEMFS capture out as base64,
 *  - compares with the native efx_imgdiff binary against the committed golden,
 *  - B2: determinism scenes are captured five times; every run must be
 *    non-blank and byte-identical to the first, and golden-matching when a
 *    golden is committed. Scenes without a golden yet are skipped.
 *
 * Usage: node tools/run_web_goldens.mjs
 * Env:   CHROME_PATH (optional path to a chrome binary)
 */
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import url from 'node:url';
import { loadPuppeteer, serveStatic, launchBrowser, hostPage } from './lib/web-host.mjs';

const puppeteer = await loadPuppeteer();

const ROOT = path.resolve(path.dirname(url.fileURLToPath(import.meta.url)), '..');
const BUILD = process.env.WEB_GOLDEN_BUILD ?? path.join(ROOT, 'build-web-golden');
const NATIVE_BUILD = process.env.NATIVE_BUILD ?? path.join(ROOT, 'build-golden-tools');
const SCENES_DIR = path.join(ROOT, 'tests', 'goldens');
const OUT_DIR = path.join(BUILD, 'goldens');
const PORT = 18123;

const PAGE_HTML = hostPage({
    title: 'efx golden capture',
    script: '/player_web_golden.js',
    verbose: true,
});

const scenes = fs
    .readdirSync(SCENES_DIR)
    .filter((s) => fs.existsSync(path.join(SCENES_DIR, s, 'main.js')));
if (scenes.length === 0) {
    console.error('no golden scenes found');
    process.exit(2);
}
fs.mkdirSync(OUT_DIR, { recursive: true });

const server = serveStatic(BUILD, { '/': PAGE_HTML }, { log: true });
await new Promise((r) => server.listen(PORT, r));

const browser = await launchBrowser({
    // chrome-headless-shell (old headless): supports
    // HeadlessExperimental.beginFrame and continuous rAF (ADR 0020)
    puppeteer,
    executablePath: process.env.CHROME_SHELL_PATH || process.env.CHROME_PATH || undefined,
});
const page = await browser.newPage();
page.on('console', (m) => console.log('[chrome]', m.text()));
page.on('pageerror', (e) => console.error('[pageerror]', e.message));
const cdp = await page.createCDPSession();

// one deterministic BeginFrame; rAF callbacks run inside it
async function beginFrame() {
    try {
        await cdp.send('HeadlessExperimental.beginFrame', {});
    } catch (e) {
        console.log('[beginFrame-error]', e.message);
    }
}

// B2 determinism scenes: captured five times on every target. The time-driven
// scene is captured at frame 6 so the fixed capture clock accumulates five
// 1/60 steps before the readback.
const DETERMINISM_SCENES = new Set([
    'text_basic',
    'skin_pose',
    'particles',
    'render_order_glyph',
    'capture_dt',
]);
const SCENE_FRAMES = { capture_dt: 6 };
const DET_RUNS = 5;

const imgdiff = path.join(NATIVE_BUILD, 'tests', 'efx_imgdiff');

async function captureOnce(scene, frame) {
    await page.goto(`http://localhost:${PORT}/?scene=${scene}&frame=${frame}`, { waitUntil: 'load' });
    // headless shell fires rAF only inside explicit BeginFrames, so the
    // driver drives the frame loop until the capture (or an error) appears
    let b64 = null;
    let err = null;
    for (let i = 0; i < 60 && !b64 && !err; i++) {
        const state = await page.evaluate(() => ({
            b64: window.Module?.['webGoldenCapture'] ?? null,
            err: window.Module?.['webGoldenError'] ?? null,
        }));
        b64 = state.b64;
        err = state.err;
        if (!b64 && !err) {
            await beginFrame();
        }
    }
    return { b64, err };
}

let failures = 0;
for (const scene of scenes) {
    const repeat = DETERMINISM_SCENES.has(scene) ? DET_RUNS : 1;
    const frame = SCENE_FRAMES[scene] ?? 2;
    const golden = path.join(SCENES_DIR, scene, 'golden.png');
    const haveGolden = fs.existsSync(golden);
    if (!haveGolden && repeat === 1) {
        console.log(`golden_web/${scene}: no golden.png yet, skipping golden comparison`);
        continue;
    }

    let firstB64 = null;
    let failed = false;
    for (let run = 1; run <= repeat; run++) {
        const label = repeat > 1 ? ` run ${run}/${repeat}` : '';
        process.stdout.write(`golden_web/${scene}${label}: `);
        const { b64, err } = await captureOnce(scene, frame);
        if (err) {
            console.log('FAIL (capture error: ' + err + ')');
            failures++;
            failed = true;
            break;
        }
        if (!b64) {
            console.log('FAIL (capture timed out)');
            failures++;
            failed = true;
            break;
        }
        const suffix = repeat > 1 ? `-run${run}` : '-actual';
        const actual = path.join(OUT_DIR, `${scene}${suffix}.png`);
        const diff = path.join(OUT_DIR, `${scene}${suffix}-diff.png`);
        fs.writeFileSync(actual, Buffer.from(b64, 'base64'));

        if (repeat > 1) {
            try {
                execFileSync(imgdiff, ['--nonblank', actual], { stdio: 'inherit' });
            } catch {
                console.log('FAIL (blank/partial capture; artifact: ' + actual + ')');
                failures++;
                failed = true;
                break;
            }
        }

        if (run > 1 && b64 !== firstB64) {
            console.log('FAIL (capture differs from run 1; artifacts: ' +
                path.join(OUT_DIR, `${scene}-run1.png`) + ' ' + actual + ')');
            failures++;
            failed = true;
            break;
        }
        if (run === 1) {
            firstB64 = b64;
        }

        if (haveGolden) {
            try {
                execFileSync(imgdiff, [actual, golden, diff], { stdio: 'inherit' });
            } catch {
                console.log('FAIL (mismatch; diff: ' + diff + ')');
                failures++;
                failed = true;
                break;
            }
        }
        console.log('PASS');
    }
    if (failed) {
        continue;
    }
}

await browser.close();
server.close();
console.log(failures === 0 ? 'all web goldens pass' : `${failures} web golden failure(s)`);
process.exit(failures === 0 ? 0 : 1);
