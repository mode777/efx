#!/usr/bin/env node
// Regenerates the committed agent-facing documentation and fails if it differs
// from what is checked in:
//
//   docs/api/            per-symbol Markdown, index.json, cheatsheet.md
//   llms.txt             curated entry map at the repository root
//   llms-full.txt        concatenated curated context
//
// The reference is generated from gallery/src/api/efx.d.ts; index.json,
// cheatsheet.md, and the llms files are generated from the same TypeDoc run by
// scripts/gen-agent-docs.mjs. Same pattern as tools/gen_prelude.py --check:
// generated output is committed, and a check mode proves it is current.
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import url from 'node:url';
import { generate } from './gen-agent-docs.mjs';

const here = path.dirname(url.fileURLToPath(import.meta.url));
const galleryDir = path.resolve(here, '..');
const repoRoot = path.resolve(galleryDir, '..');
const committedDir = path.join(repoRoot, 'docs', 'api');

const isWindows = process.platform === 'win32';
const typedocBin = path.join(
    galleryDir,
    'node_modules',
    '.bin',
    isWindows ? 'typedoc.cmd' : 'typedoc',
);

function listFiles(root) {
    const out = [];
    const walk = (dir, prefix) => {
        for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
            const rel = prefix ? `${prefix}/${entry.name}` : entry.name;
            if (entry.isDirectory()) {
                walk(path.join(dir, entry.name), rel);
            } else {
                out.push(rel);
            }
        }
    };
    if (fs.existsSync(root)) {
        walk(root, '');
    }
    return out.sort();
}

function compareTrees(committedRoot, generatedRoot, label, problems) {
    const committed = listFiles(committedRoot);
    const generated = listFiles(generatedRoot);
    const committedSet = new Set(committed);
    const generatedSet = new Set(generated);

    for (const file of generated) {
        if (!committedSet.has(file)) problems.push(`missing from ${label}: ${file}`);
    }
    for (const file of committed) {
        if (!generatedSet.has(file)) problems.push(`stale file in ${label}: ${file}`);
    }
    for (const file of committed) {
        if (!generatedSet.has(file)) continue;
        const a = fs.readFileSync(path.join(committedRoot, file));
        const b = fs.readFileSync(path.join(generatedRoot, file));
        if (!a.equals(b)) problems.push(`content differs: ${label}/${file}`);
    }
}

function structuralChecks(tmpDocs, tmpRoot, problems) {
    const indexPath = path.join(tmpDocs, 'index.json');
    if (!fs.existsSync(indexPath)) {
        problems.push('missing generated docs/api/index.json');
        return;
    }
    let index;
    try {
        index = JSON.parse(fs.readFileSync(indexPath, 'utf8'));
    } catch (error) {
        problems.push(`docs/api/index.json does not parse: ${error.message}`);
        return;
    }
    if (index.schemaVersion !== 1) {
        problems.push(`docs/api/index.json: unexpected schemaVersion ${index.schemaVersion}`);
    }
    if (!Array.isArray(index.symbols) || index.symbols.length === 0) {
        problems.push('docs/api/index.json: symbols must be a non-empty array');
    } else if (index.symbolCount !== index.symbols.length) {
        problems.push(
            `docs/api/index.json: symbolCount ${index.symbolCount} != ${index.symbols.length} entries`,
        );
    } else {
        for (const symbol of index.symbols) {
            if (!symbol.summary || !symbol.summary.trim()) {
                problems.push(`docs/api/index.json: empty summary for ${symbol.name}`);
            }
            if (symbol.doc) {
                const page = symbol.doc.split('#')[0];
                if (!fs.existsSync(path.join(tmpDocs, page))) {
                    problems.push(
                        `docs/api/index.json: doc link missing for ${symbol.name}: ${page}`,
                    );
                }
            }
        }
    }

    const jsonlPath = path.join(tmpDocs, 'index.jsonl');
    if (!fs.existsSync(jsonlPath)) {
        problems.push('missing generated docs/api/index.jsonl');
    } else {
        const lines = fs.readFileSync(jsonlPath, 'utf8').trimEnd().split('\n');
        if (lines.length !== index.symbols.length) {
            problems.push(
                `docs/api/index.jsonl: ${lines.length} lines != ${index.symbols.length} symbols`,
            );
        }
        for (const line of lines) {
            try {
                JSON.parse(line);
            } catch {
                problems.push('docs/api/index.jsonl: a line does not parse as JSON');
                break;
            }
        }
    }

    const llmsPath = path.join(tmpRoot, 'llms.txt');
    if (!fs.existsSync(llmsPath)) {
        problems.push('missing generated llms.txt');
        return;
    }
    const llms = fs.readFileSync(llmsPath, 'utf8');
    for (const match of llms.matchAll(/\]\(([^)\s]+)\)/g)) {
        const link = match[1];
        if (/^[a-z]+:/i.test(link) || link.startsWith('#')) continue;
        if (!fs.existsSync(path.join(repoRoot, link))) {
            problems.push(`llms.txt links a missing path: ${link}`);
        }
    }
}

const tmpDir = fs.mkdtempSync(path.join(os.tmpdir(), 'efx-docs-check-'));
const tmpDocs = path.join(tmpDir, 'docs', 'api');
const tmpJson = path.join(tmpDir, 'typedoc.json');
let failed = false;

try {
    execFileSync(
        typedocBin,
        [
            '--options',
            'typedoc.markdown.json',
            '--out',
            tmpDocs,
            '--json',
            tmpJson,
        ],
        { cwd: galleryDir, stdio: 'inherit' },
    );

    generate({ rawJsonPath: tmpJson, docsDir: tmpDocs, rootDir: tmpDir });

    const problems = [];
    compareTrees(committedDir, tmpDocs, 'docs/api', problems);
    for (const name of ['llms.txt', 'llms-full.txt']) {
        const committedPath = path.join(repoRoot, name);
        const generatedPath = path.join(tmpDir, name);
        if (!fs.existsSync(committedPath)) {
            problems.push(`missing from repository root: ${name}`);
        } else if (
            !fs.existsSync(generatedPath) ||
            !fs.readFileSync(committedPath).equals(fs.readFileSync(generatedPath))
        ) {
            problems.push(`content differs: ${name}`);
        }
    }
    structuralChecks(tmpDocs, tmpDir, problems);

    if (problems.length) {
        console.error('docs:check failed — generated documentation is out of date:');
        for (const problem of problems) {
            console.error(`  ${problem}`);
        }
        console.error(
            '\nRun `npm --prefix gallery run docs:markdown` and commit docs/api/, llms.txt, and llms-full.txt.',
        );
        failed = true;
    } else {
        console.log(
            `docs:check: up to date (${listFiles(committedDir).length} docs/api files + llms.txt + llms-full.txt)`,
        );
    }
} finally {
    fs.rmSync(tmpDir, { recursive: true, force: true });
}

process.exit(failed ? 1 : 0);
