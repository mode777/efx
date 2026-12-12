import fs from 'node:fs';
import path from 'node:path';
import { CliError, log } from '../log.js';
import { resolveProject } from '../project.js';

function readJson(file) {
    try {
        return JSON.parse(fs.readFileSync(file, 'utf8'));
    } catch (err) {
        throw new CliError(`cannot read ${file}: ${err.message}`);
    }
}

export function initCommand({ dir = '.', cwd = process.cwd(), cliVersion = '0.1.0' } = {}) {
    const project = resolveProject(path.resolve(cwd, dir));
    let changed = false;

    const manifestPath = path.join(project.dir, 'efx.json');
    if (!fs.existsSync(manifestPath)) {
        const manifest = {
            name: project.name,
            root: path.relative(project.dir, project.root).replace(/\\/g, '/') || '.',
            version: project.version,
        };
        fs.writeFileSync(manifestPath, JSON.stringify(manifest, null, 2) + '\n');
        log.info(`[efx] wrote ${manifestPath}`);
        changed = true;
    } else {
        log.info(`[efx] kept existing ${manifestPath}`);
    }

    const packagePath = path.join(project.dir, 'package.json');
    let pkg = null;
    if (fs.existsSync(packagePath)) {
        pkg = readJson(packagePath);
        if (pkg === null || typeof pkg !== 'object' || Array.isArray(pkg)) {
            throw new CliError(`invalid package.json: ${packagePath}`);
        }
    } else {
        pkg = { name: project.name, private: true, version: project.version, type: 'commonjs' };
    }

    pkg.scripts = pkg.scripts || {};
    const scripts = {
        start: 'efx run',
        web: 'efx run --web',
        pack: 'efx pack',
        export: 'efx export --platform all',
    };
    for (const [key, value] of Object.entries(scripts)) {
        if (!pkg.scripts[key]) {
            pkg.scripts[key] = value;
            changed = true;
        }
    }
    pkg.devDependencies = pkg.devDependencies || {};
    if (!pkg.devDependencies['efx-cli']) {
        pkg.devDependencies['efx-cli'] = `^${cliVersion}`;
        changed = true;
    }
    if (changed) {
        fs.writeFileSync(packagePath, JSON.stringify(pkg, null, 2) + '\n');
        log.info(`[efx] wrote ${packagePath}`);
    } else {
        log.info(`[efx] ${packagePath} is already configured`);
    }

    log.info(`[efx] project root: ${project.root}`);
    return 0;
}
