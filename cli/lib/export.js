// Standalone export: combine a prebuilt runtime, the packed game zip, and the
// ADR 0077 footer. Outputs are staged first so a failed target leaves no
// partial artifact. No compilation, signing, notarization, or icon work.

import fs from 'node:fs';
import path from 'node:path';
import {
    artifactName,
    hostTarget,
    isNativeTarget,
    resolveTarget,
    WEB_TARGET,
} from './platform.js';
import { sanitizeName } from './project.js';
import { buildArtifact, readFooter, FOOTER_SIZE } from './payload.js';
import { resolveRuntime } from './runtime.js';
import { checkWebAssets } from './web.js';
import { CliError } from './log.js';
import { cliRoot } from './info.js';

function splitPlatforms(value) {
    return String(value || 'host')
        .split(',')
        .map((s) => s.trim())
        .filter(Boolean);
}

export function resolveExportTargets({ platform, arch, env = process.env, published = [] } = {}) {
    const requested = splitPlatforms(platform);
    const out = [];
    const add = (target) => {
        if (!out.includes(target)) out.push(target);
    };
    if (requested.length === 1 && requested[0] === 'all') {
        const targets = published.filter((t) => isNativeTarget(t));
        if (targets.length === 0) {
            throw new CliError(
                'this CLI has no published native target list for --platform all; ' +
                    'pass explicit targets or set EFX_TARGETS'
            );
        }
        for (const t of targets) add(t);
        return out;
    }
    for (const id of requested) {
        add(resolveTarget(id, { platform: process.platform, arch }));
    }
    return out;
}

function xmlEscape(value) {
    return String(value)
        .replace(/&/g, '&amp;')
        .replace(/</g, '&lt;')
        .replace(/>/g, '&gt;')
        .replace(/"/g, '&quot;')
        .replace(/'/g, '&apos;');
}

function plist(name, version, bundleId) {
    return `<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleExecutable</key>
  <string>${xmlEscape(name)}</string>
  <key>CFBundleName</key>
  <string>${xmlEscape(name)}</string>
  <key>CFBundleDisplayName</key>
  <string>${xmlEscape(name)}</string>
  <key>CFBundleIdentifier</key>
  <string>${xmlEscape(bundleId)}</string>
  <key>CFBundlePackageType</key>
  <string>APPL</string>
  <key>CFBundleShortVersionString</key>
  <string>${xmlEscape(version)}</string>
  <key>CFBundleVersion</key>
  <string>1</string>
  <key>LSMinimumSystemVersion</key>
  <string>10.13</string>
  <key>NSHighResolutionCapable</key>
  <true/>
</dict>
</plist>
`;
}

function chmodExecutable(file) {
    if (process.platform !== 'win32') {
        fs.chmodSync(file, 0o755);
    }
}

function writeNative(stage, target, name, player, gameZip, version) {
    const dir = path.join(stage, target);
    fs.mkdirSync(dir, { recursive: true });
    const artifact = buildArtifact(player, gameZip);
    const footer = readFooter(artifact.subarray(artifact.length - FOOTER_SIZE), artifact.length);
    if (footer.size !== gameZip.length) {
        throw new CliError('internal error: payload footer size mismatch');
    }

    if (target.startsWith('darwin-')) {
        const app = path.join(dir, artifactName(name, target));
        const macos = path.join(app, 'Contents', 'MacOS');
        const contents = path.join(app, 'Contents');
        fs.mkdirSync(macos, { recursive: true });
        const executable = path.join(macos, name);
        fs.writeFileSync(executable, artifact);
        chmodExecutable(executable);
        fs.writeFileSync(
            path.join(contents, 'Info.plist'),
            plist(name, version, `org.efx.${name.toLowerCase()}`)
        );
        return path.join(app);
    }

    const file = path.join(dir, artifactName(name, target));
    fs.writeFileSync(file, artifact);
    if (!target.startsWith('win32-')) {
        chmodExecutable(file);
    }
    return file;
}

function writeWeb(stage, name, gameZip, webDir) {
    const dir = path.join(stage, WEB_TARGET);
    fs.mkdirSync(dir, { recursive: true });
    for (const file of ['player_web.js', 'player_web.wasm', 'player_web.data']) {
        fs.copyFileSync(path.join(webDir, file), path.join(dir, file));
    }
    const page = path.join(webDir, 'play.html');
    if (!fs.existsSync(page)) {
        throw new CliError(`web export page is missing: ${page}`);
    }
    fs.copyFileSync(page, path.join(dir, 'index.html'));
    fs.writeFileSync(path.join(dir, 'game.zip'), gameZip);
    return path.join(dir, 'index.html');
}

export function exportProject({
    project,
    targets,
    outDir = path.join(project.dir, 'dist'),
    name = project.name,
    version = project.version,
    playerVersion,
    playerOverride = null,
    cache,
    env = process.env,
    log = console,
    pack,
    webDir = path.join(cliRoot, 'web'),
} = {}) {
    if (!project || !targets || targets.length === 0) {
        throw new CliError('exportProject requires a project and at least one target');
    }
    const safeName = sanitizeName(name);
    const nativeTargets = targets.filter((t) => isNativeTarget(t));
    const webTargets = targets.filter((t) => t === WEB_TARGET);
    if (playerOverride && nativeTargets.length > 1) {
        throw new CliError('--player can be used with only one native target');
    }
    if (playerOverride) {
        const host = hostTarget();
        if (!host || nativeTargets.some((t) => t !== host)) {
            throw new CliError(
                '--player is a local binary and can only be used for the host target'
            );
        }
    }

    const packed = pack(project);
    const runtimes = new Map();
    for (const target of nativeTargets) {
        runtimes.set(
            target,
            resolveRuntime({
                target,
                version: playerVersion,
                project,
                playerOverride: nativeTargets.length === 1 ? playerOverride : null,
                cache,
                env,
            })
        );
    }
    const webAssets = webTargets.length ? checkWebAssets(webDir) : null;

    fs.mkdirSync(outDir, { recursive: true });
    const stage = fs.mkdtempSync(path.join(outDir, '.efx-export-'));
    const outputs = [];
    try {
        for (const target of targets) {
            let artifact;
            if (target === WEB_TARGET) {
                artifact = writeWeb(stage, safeName, packed.buffer, webAssets);
            } else {
                if (!isNativeTarget(target)) {
                    throw new CliError(`unsupported export target: ${target}`);
                }
                const runtime = runtimes.get(target);
                const player = fs.readFileSync(runtime.path);
                artifact = writeNative(
                    stage,
                    target,
                    safeName,
                    player,
                    packed.buffer,
                    version
                );
            }
            outputs.push({ target, relative: path.relative(stage, artifact) });
        }
        for (const target of targets) {
            const source = path.join(stage, target);
            const dest = path.join(outDir, target);
            fs.rmSync(dest, { recursive: true, force: true });
            fs.renameSync(source, dest);
        }
    } finally {
        fs.rmSync(stage, { recursive: true, force: true });
    }

    for (const out of outputs) {
        out.path = path.join(outDir, out.relative);
        log.info(`[efx] exported ${out.target}: ${out.path}`);
    }
    return { outputs, zipSize: packed.size };
}
