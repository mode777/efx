import path from 'node:path';
import { resolveProject, ensureMain } from '../project.js';
import { runBuild } from '../build.js';
import { packToFile } from '../pack.js';
import { log } from '../log.js';

export function packCommand({
    dir = '.',
    out,
    name,
    noBuild = false,
    cwd = process.cwd(),
    env = process.env,
} = {}) {
    const project = resolveProject(path.resolve(cwd, dir), { requireMain: false });
    runBuild(project, { skip: noBuild, env });
    ensureMain(project);
    const result = packToFile(project, { out, name });
    log.info(`[efx] packed ${result.entries.length} files -> ${result.path} (${result.size} bytes)`);
    return 0;
}
