#!/usr/bin/env node
// Generates the agent-facing views of the API reference from the same pinned
// TypeDoc JSON that produces docs/api/. Deterministic: the output is a pure
// function of the declaration plus the committed docs tree.
//
//   docs/api/index.json    normalized, machine-readable symbol index
//   docs/api/cheatsheet.md one line per public symbol, grouped by domain
//   llms.txt               curated entry map at the repository root
//   llms-full.txt          concatenation of the curated set
//
// Usage:
//   node scripts/gen-agent-docs.mjs --json ../.tmp/typedoc-api.json
//   node scripts/gen-agent-docs.mjs --site        # copy llms files into public/
//
// docs:check imports generate() to regenerate into a temp tree and compare.
import fs from 'node:fs';
import path from 'node:path';
import url from 'node:url';

const here = path.dirname(url.fileURLToPath(import.meta.url));
const galleryDir = path.resolve(here, '..');
const repoRoot = path.resolve(galleryDir, '..');

const SCHEMA_VERSION = 1;
const SOURCE = 'gallery/src/api/efx.d.ts';
const DOC_HEADER =
    'Generated from `gallery/src/api/efx.d.ts` by ' +
    '`npm --prefix gallery run docs:markdown`. Do not edit.';

// Domain grouping for the `efx.*` sub-namespaces. The namespace interfaces
// (EfxGraphics, …) are grouped under "Interfaces" by the reference's own tag
// taxonomy, which is not useful in a domain-ordered cheatsheet.
const NAMESPACE_GROUPS = {
    graphics: 'Graphics',
    math: 'Math',
    io: 'IO',
    physics: 'Physics',
    audio: 'Audio',
    noise: 'Noise',
    keyboard: 'Input',
    mouse: 'Input',
    gamepad: 'Input',
    window: 'Input',
    color: 'Values',
    time: 'Runtime',
    video: 'Video',
};

// Fixed ordered set for llms-full.txt. Paths are repo-root relative.
const FULL_CONTEXT = [
    'README.md',
    'vision.md',
    'docs/api/cheatsheet.md',
    'docs/api/README.md',
    'docs/js-api.md',
    'AGENTS.md',
    'docs/decisions/README.md',
];

const KIND = {
    Variable: 32,
    Function: 64,
    Class: 128,
    Interface: 256,
    Property: 1024,
    Method: 2048,
    TypeAlias: 2097152,
};

// Cheatsheet ordering inside a domain group: namespaces, then callable /
// property surface, then data shapes.
const KIND_RANK = {
    namespace: 0,
    method: 1,
    property: 1,
    interface: 2,
    type: 2,
};

function isHidden(reflection) {
    const tags = reflection?.comment?.modifierTags ?? [];
    return tags.includes('@hidden');
}

function textOf(parts) {
    return (parts ?? [])
        .map((part) => part.text ?? '')
        .join('')
        .replace(/\s+/g, ' ')
        .trim();
}

function commentOf(reflection) {
    return reflection?.comment ?? reflection?.signatures?.[0]?.comment ?? null;
}

function summaryOf(reflection) {
    return textOf(commentOf(reflection)?.summary);
}

function blockTagOf(reflection, tag) {
    return (commentOf(reflection)?.blockTags ?? []).find((b) => b.tag === tag) ?? null;
}

function firstSentence(text) {
    const match = text.match(/^.*?[.!?](?=\s|$)/);
    return (match ? match[0] : text).trim();
}

function extractDefault(description) {
    const paren = description.match(/\(default\s+`?([^`)]+?)`?\)/i);
    if (paren) return paren[1].trim();
    const to = description.match(
        /\bdefaults?\s+to\s+(`[^`]+`|'[^']+'|"[^"]+"|null|true|false|-?\d+(?:\.\d+)?)/i,
    );
    if (to) return to[1].replace(/^`|`$/g, '').trim();
    return undefined;
}

function renderType(type) {
    if (!type) return 'unknown';
    switch (type.type) {
        case 'intrinsic':
            return type.name;
        case 'literal':
            return typeof type.value === 'string'
                ? JSON.stringify(type.value)
                : String(type.value);
        case 'reference': {
            const args = type.typeArguments ?? [];
            const suffix = args.length ? `<${args.map(renderType).join(', ')}>` : '';
            return `${type.name}${suffix}`;
        }
        case 'array': {
            const inner = renderType(type.elementType);
            return /[|&]/.test(inner) ? `(${inner})[]` : `${inner}[]`;
        }
        case 'union': {
            const parts = (type.types ?? []).map(renderType);
            if (parts.length > 12) {
                return [...parts.slice(0, 8), `… (${parts.length} total)`].join(' | ');
            }
            return parts.join(' | ');
        }
        case 'intersection':
            return (type.types ?? []).map(renderType).join(' & ');
        case 'tuple':
            return `[${(type.elements ?? []).map(renderType).join(', ')}]`;
        case 'reflection': {
            const declaration = type.declaration ?? {};
            if (declaration.signatures?.length) {
                const sig = declaration.signatures[0];
                return `(${renderParams(sig.parameters ?? [])}) => ${renderType(sig.type)}`;
            }
            if (declaration.children?.length) return '{ … }';
            return '{}';
        }
        case 'typeOperator':
            return `${type.operator} ${renderType(type.target)}`;
        case 'indexedAccess':
            return `${renderType(type.objectType)}[${renderType(type.indexType)}]`;
        case 'query':
            return `typeof ${renderType(type.queryType)}`;
        case 'predicate':
            return `${type.asserts ? 'asserts ' : ''}${type.name}${
                type.targetType ? ` is ${renderType(type.targetType)}` : ''
            }`;
        case 'rest':
            return `...${renderType(type.elementType)}`;
        case 'optional':
            return `${renderType(type.elementType)}?`;
        case 'namedTupleMember':
            return `${type.name}${type.isOptional ? '?' : ''}: ${renderType(type.elementType)}`;
        case 'templateLiteral':
            return 'string';
        case 'inferred':
            return 'unknown';
        default:
            return type.name ?? 'unknown';
    }
}

function renderParams(parameters) {
    return (parameters ?? [])
        .map((param) => {
            const rest = param.flags?.isRest ? '...' : '';
            const optional = param.flags?.isOptional ? '?' : '';
            const value = param.defaultValue ? ` = ${param.defaultValue}` : '';
            return `${rest}${param.name}${optional}: ${renderType(param.type)}${value}`;
        })
        .join(', ');
}

function defaultOfParam(param) {
    if (param.defaultValue !== undefined) return String(param.defaultValue);
    return extractDefault(summaryOf(param));
}

function fieldsOf(declaration) {
    return (declaration?.children ?? [])
        .filter((child) => child.kind === KIND.Property)
        .map((child) => {
            const description = summaryOf(child);
            const field = {
                name: child.name,
                type: renderType(child.type),
                required: !child.flags?.isOptional,
            };
            if (description) field.description = description;
            const value = extractDefault(description);
            if (value !== undefined) field.default = value;
            return field;
        });
}

function paramsOf(signature) {
    return (signature?.parameters ?? []).map((param) => {
        const record = {
            name: param.name,
            type: renderType(param.type),
            required: !param.flags?.isOptional,
        };
        if (param.flags?.isRest) record.rest = true;
        const description = summaryOf(param);
        if (description) record.description = description;
        const value = defaultOfParam(param);
        if (value !== undefined) record.default = value;
        const fields = fieldsOf(param.type?.declaration);
        if (fields.length) record.fields = fields;
        return record;
    });
}

function throwsOf(reflection, summary) {
    const out = [];
    const tag = blockTagOf(reflection, '@throws');
    if (tag) out.push(textOf(tag.content));
    for (const sentence of summary.split(/(?<=[.!?])\s+/)) {
        if (/\bthrows?\b/i.test(sentence)) out.push(sentence.trim());
    }
    return [...new Set(out.filter(Boolean))];
}

function hasExample(reflection) {
    const tags = [
        ...(reflection?.comment?.blockTags ?? []),
        ...(reflection?.signatures?.[0]?.comment?.blockTags ?? []),
    ];
    return tags.some((tag) => tag.tag === '@example');
}

function pageMap(docsDir) {
    const map = new Map();
    const walk = (dir, prefix) => {
        if (!fs.existsSync(dir)) return;
        for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
            const rel = prefix ? `${prefix}/${entry.name}` : entry.name;
            if (entry.isDirectory()) {
                walk(path.join(dir, entry.name), rel);
            } else if (entry.name.endsWith('.md') && entry.name !== 'README.md') {
                map.set(entry.name.slice(0, -3), rel);
            }
        }
    };
    walk(docsDir, '');
    return map;
}

function anchor(name) {
    return name.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '');
}

function groupRank(group, groupOrder) {
    const index = groupOrder.indexOf(group);
    if (index !== -1) return index;
    const star = groupOrder.indexOf('*');
    return star === -1 ? groupOrder.length : star;
}

function buildModel(raw, { docsDir, groupOrder }) {
    const pages = pageMap(docsDir);
    const byId = new Map();
    const walk = (node) => {
        byId.set(node.id, node);
        for (const child of node.children ?? []) walk(child);
    };
    walk(raw);

    const groupById = new Map();
    for (const group of raw.groups ?? []) {
        for (const id of group.children ?? []) groupById.set(id, group.title);
    }

    const efxVariable = (raw.children ?? []).find(
        (node) => node.name === 'efx' && node.kind === KIND.Variable,
    );
    const efx = efxVariable ? byId.get(efxVariable.type?.target) : null;

    // target id -> { prefix, prop, group, summary }
    const namespaces = new Map();
    for (const member of efx?.children ?? []) {
        if (member.type?.type === 'reference' && byId.has(member.type.target)) {
            namespaces.set(member.type.target, {
                prefix: `efx.${member.name}`,
                prop: member.name,
                summary: summaryOf(member),
            });
        }
    }

    const symbols = [];
    const add = (symbol) => symbols.push(symbol);

    const docFor = (pageName, memberName) => {
        const rel = pages.get(pageName);
        if (!rel) return null;
        return memberName ? `${rel}#${anchor(memberName)}` : rel;
    };

    const addOperation = (reflection, name, group, doc, fallbackNarrative) => {
        const signature = reflection.signatures?.[0];
        const summary = summaryOf(reflection) || fallbackNarrative || '';
        const record = {
            name,
            kind: reflection.kind === KIND.Method ? 'method' : 'property',
            group,
            signature:
                reflection.kind === KIND.Method
                    ? `${name}(${renderParams(signature?.parameters)})${
                          signature?.type ? `: ${renderType(signature.type)}` : ''
                      }`
                    : `${name}: ${renderType(reflection.type)}`,
            summary,
        };
        if (reflection.kind === KIND.Method) {
            const params = paramsOf(signature);
            if (params.length) record.params = params;
            const returns = renderType(signature?.type);
            if (returns !== 'void') record.returns = returns;
        }
        const thrown = throwsOf(reflection, summary);
        if (thrown.length) record.throws = thrown;
        if (hasExample(reflection)) record.example = true;
        if (doc) record.doc = doc;
        add(record);
    };

    for (const declaration of raw.children ?? []) {
        if (isHidden(declaration)) continue;
        if (declaration.id === efx?.id) continue; // documented through `efx`

        const namespace = namespaces.get(declaration.id);
        if (namespace) {
            const group =
                NAMESPACE_GROUPS[namespace.prop] ??
                groupById.get(declaration.id) ??
                'Other';
            const doc = docFor(declaration.name);
            const namespaceSummary =
                summaryOf(declaration) || namespace.summary || `Members of \`${namespace.prefix}\`.`;
            add({
                name: namespace.prefix,
                kind: 'namespace',
                group,
                signature: namespace.prefix,
                summary: namespaceSummary,
                ...(doc ? { doc } : {}),
            });
            for (const member of declaration.children ?? []) {
                if (isHidden(member)) continue;
                if (member.kind !== KIND.Method && member.kind !== KIND.Property) continue;
                addOperation(
                    member,
                    `${namespace.prefix}.${member.name}`,
                    group,
                    docFor(declaration.name, member.name),
                );
            }
            continue;
        }

        if (declaration.kind === KIND.TypeAlias) {
            const doc = docFor(declaration.name);
            const record = {
                name: declaration.name,
                kind: 'type',
                group: groupById.get(declaration.id) ?? 'Other',
                signature: `type ${declaration.name}`,
                summary: summaryOf(declaration),
            };
            const rendered = renderType(declaration.type);
            if (rendered.length <= 200) record.type = rendered;
            if (
                declaration.type?.type === 'union' &&
                (declaration.type.types ?? []).every((t) => t.type === 'literal')
            ) {
                record.values = declaration.type.types.map((t) => t.value);
            }
            if (hasExample(declaration)) record.example = true;
            if (doc) record.doc = doc;
            add(record);
            continue;
        }

        if (declaration.kind === KIND.Interface || declaration.kind === KIND.Class) {
            const group = groupById.get(declaration.id) ?? 'Other';
            const doc = docFor(declaration.name);
            const record = {
                name: declaration.name,
                kind: 'interface',
                group,
                signature: `interface ${declaration.name}`,
                summary: summaryOf(declaration),
            };
            const fields = fieldsOf(declaration);
            if (fields.length) record.fields = fields;
            if (hasExample(declaration)) record.example = true;
            if (doc) record.doc = doc;
            add(record);

            for (const member of declaration.children ?? []) {
                if (isHidden(member)) continue;
                if (member.kind !== KIND.Method) continue;
                addOperation(
                    member,
                    `${declaration.name}.${member.name}`,
                    group,
                    docFor(declaration.name, member.name),
                );
            }
            continue;
        }
    }

    // The `efx` global itself leads the index.
    if (efxVariable && !isHidden(efxVariable)) {
        const summary = summaryOf(efxVariable);
        const doc = docFor('efx');
        add({
            name: 'efx',
            kind: 'namespace',
            group: groupById.get(efxVariable.id) ?? 'Start Here',
            signature: 'efx',
            summary,
            ...(doc ? { doc } : {}),
        });
        for (const member of efx?.children ?? []) {
            if (isHidden(member)) continue;
            if (member.kind !== KIND.Method && member.kind !== KIND.Property) continue;
            if (member.type?.type === 'reference' && namespaces.has(member.type.target)) continue;
            addOperation(
                member,
                `efx.${member.name}`,
                groupById.get(efxVariable.id) ?? 'Start Here',
                docFor('efx', member.name),
            );
        }
    }

    // Include any public top-level variable/function not covered above.
    for (const declaration of raw.children ?? []) {
        if (isHidden(declaration)) continue;
        if (declaration.id === efxVariable?.id || declaration.id === efx?.id) continue;
        if (namespaces.has(declaration.id)) continue;
        if (
            declaration.kind === KIND.Variable ||
            declaration.kind === KIND.Function
        ) {
            const doc = docFor(declaration.name);
            addOperation(
                declaration,
                declaration.name,
                groupById.get(declaration.id) ?? 'Other',
                doc,
            );
        }
    }

    const rank = (symbol) => groupRank(symbol.group, groupOrder);
    symbols.sort((a, b) => {
        const byGroup = rank(a) - rank(b);
        if (byGroup !== 0) return byGroup;
        if (a.group !== b.group) return a.group < b.group ? -1 : 1;
        const byKind = KIND_RANK[a.kind] - KIND_RANK[b.kind];
        if (byKind !== 0) return byKind;
        return a.name < b.name ? -1 : a.name > b.name ? 1 : 0;
    });

    return {
        schemaVersion: SCHEMA_VERSION,
        source: SOURCE,
        generator: 'npm --prefix gallery run docs:markdown',
        symbolCount: symbols.length,
        groups: [...new Set(symbols.map((s) => s.group))],
        symbols,
    };
}

function renderIndex(model) {
    return `${JSON.stringify(model, null, 2)}\n`;
}

function renderIndexLines(model) {
    return `${model.symbols.map((symbol) => JSON.stringify(symbol)).join('\n')}\n`;
}

function renderCheatsheet(model) {
    const lines = [
        '# EFX API cheatsheet',
        '',
        DOC_HEADER,
        'One line per public symbol; full prose lives in `docs/api/`.',
        `${model.symbolCount} symbols.`,
        '',
    ];
    let group = null;
    for (const symbol of model.symbols) {
        if (symbol.group !== group) {
            if (lines[lines.length - 1] !== '') lines.push('');
            group = symbol.group;
            lines.push(`## ${group}`, '');
        }
        const summary = firstSentence(symbol.summary);
        lines.push(
            `- \`${symbol.signature}\`${summary ? ` — ${summary}` : ''}`,
        );
    }
    return `${lines.join('\n')}\n`;
}

function renderLlms(model) {
    return `# EFX

> Fixed-function, PS2-era 3D engine with an embedded ES6 scripting layer.
> One global \`efx\`; game scripts run unchanged on Windows, Linux, macOS, and
> the browser.

${model.symbolCount} public API symbols, indexed below. Generated by
\`npm --prefix gallery run docs:markdown\`.

## Start Here

- [Quickstart](README.md): a resource root with a \`main.js\` entry
- [API cheatsheet](docs/api/cheatsheet.md): every symbol on one page
- [API reference](docs/api/README.md): per-symbol pages
- [API index](docs/api/index.json): machine-readable signatures

## Authoring

- [API design guidelines](docs/js-api.md)
- [Runnable samples](gallery/samples/curated/)
- [Type declarations](gallery/src/api/efx.d.ts): source of truth

## Requirements & rationale

- [Specs](openspec/specs/): pinned required behavior
- [ADRs](docs/decisions/README.md): durable decisions and why

## Build & verify

- [AGENTS.md](AGENTS.md): agent workflow and invariants
- [CONTRIBUTING.md](CONTRIBUTING.md): build, test, and gate
- [Verification server](docs/verification-server.md)
`;
}

function renderLlmsFull(model, rootDir) {
    const sections = [];
    for (const rel of FULL_CONTEXT) {
        if (rel === 'docs/api/cheatsheet.md') {
            sections.push([rel, renderCheatsheet(model)]);
            continue;
        }
        // docs/api/* is regenerated next to the caller's markdown output; the
        // rest of the curated set is static repository content.
        const base = rel.startsWith('docs/api/') ? rootDir : repoRoot;
        const file = path.join(base, rel);
        if (!fs.existsSync(file)) continue;
        sections.push([rel, fs.readFileSync(file, 'utf8')]);
    }
    const header =
        '# EFX full agent context\n\n' +
        'Generated by `npm --prefix gallery run docs:markdown` from the sections ' +
        'below. Do not edit.\n';
    const body = sections
        .map(([rel, text]) => `\n# ---- ${rel} ----\n\n${text.trimEnd()}\n`)
        .join('');
    return `${header}${body}`;
}

function renderFiles(model, { rootDir }) {
    return {
        'index.json': renderIndex(model),
        'index.jsonl': renderIndexLines(model),
        'cheatsheet.md': renderCheatsheet(model),
        'llms.txt': renderLlms(model),
        'llms-full.txt': renderLlmsFull(model, rootDir),
    };
}

export function generate({ rawJsonPath, docsDir, rootDir }) {
    const raw = JSON.parse(fs.readFileSync(rawJsonPath, 'utf8'));
    const groupOrder = JSON.parse(
        fs.readFileSync(path.join(galleryDir, 'typedoc.json'), 'utf8'),
    ).groupOrder;
    const model = buildModel(raw, { docsDir, groupOrder });
    const files = renderFiles(model, { rootDir });
    fs.mkdirSync(docsDir, { recursive: true });
    fs.writeFileSync(path.join(docsDir, 'index.json'), files['index.json']);
    fs.writeFileSync(path.join(docsDir, 'index.jsonl'), files['index.jsonl']);
    fs.writeFileSync(path.join(docsDir, 'cheatsheet.md'), files['cheatsheet.md']);
    fs.writeFileSync(path.join(rootDir, 'llms.txt'), files['llms.txt']);
    fs.writeFileSync(path.join(rootDir, 'llms-full.txt'), files['llms-full.txt']);
    return { model, files };
}

export function copyToSite({ rootDir = repoRoot, docsDir = path.join(repoRoot, 'docs', 'api') } = {}) {
    const targets = [
        path.join(galleryDir, 'public'),
        path.join(galleryDir, 'dist'),
    ];
    for (const target of targets) {
        fs.mkdirSync(target, { recursive: true });
        for (const name of ['llms.txt', 'llms-full.txt']) {
            fs.copyFileSync(path.join(rootDir, name), path.join(target, name));
        }
        const docsTarget = path.join(target, 'docs', 'api');
        fs.mkdirSync(docsTarget, { recursive: true });
        for (const name of ['cheatsheet.md', 'index.json', 'index.jsonl']) {
            fs.copyFileSync(path.join(docsDir, name), path.join(docsTarget, name));
        }
    }
    return path.join(galleryDir, 'public');
}

function parseArgs(argv) {
    const options = {
        json: null,
        docsDir: path.join(repoRoot, 'docs', 'api'),
        rootDir: repoRoot,
        site: false,
    };
    for (let i = 0; i < argv.length; i += 1) {
        const arg = argv[i];
        if (arg === '--json') options.json = argv[++i];
        else if (arg === '--docs') options.docsDir = path.resolve(argv[++i]);
        else if (arg === '--root') options.rootDir = path.resolve(argv[++i]);
        else if (arg === '--site') options.site = true;
        else {
            console.error(`gen-agent-docs: unknown argument: ${arg}`);
            process.exit(2);
        }
    }
    return options;
}

function main() {
    const options = parseArgs(process.argv.slice(2));
    if (options.site) {
        const siteDir = copyToSite({
            rootDir: options.rootDir,
            docsDir: options.docsDir,
        });
        console.log(`gen-agent-docs: copied agent docs -> ${path.relative(repoRoot, siteDir)}`);
        if (!options.json) return;
    }
    if (!options.json) {
        console.error('gen-agent-docs: --json <typedoc.json> is required');
        process.exit(2);
    }
    const { model, files } = generate({
        rawJsonPath: options.json,
        docsDir: options.docsDir,
        rootDir: options.rootDir,
    });
    const sizes = Object.entries(files)
        .map(([name, text]) => `${name}=${(Buffer.byteLength(text) / 1024).toFixed(1)}K`)
        .join(' ');
    console.log(`gen-agent-docs: ${model.symbolCount} symbols (${sizes})`);
}

if (import.meta.url === url.pathToFileURL(process.argv[1]).href) {
    main();
}
