import path from 'node:path';
import { resolveProject, ensureMain } from '../project.js';
import { runBuild } from '../build.js';
import { packProject } from '../pack.js';
import { resolveExportTargets, exportProject } from '../export.js';
import { playerVersion as defaultPlayerVersion, publishedTargets } from '../info.js';
import { log } from '../log.js';

export function exportCommand({
    dir = '.',
    platform,
    arch,
    out,
    name,
    version,
    player,
    noBuild = false,
    cwd = process.cwd(),
    env = process.env,
} = {}) {
    const project = resolveProject(path.resolve(cwd, dir), { requireMain: false });
    runBuild(project, { skip: noBuild, env });
    ensureMain(project);

    const targets = resolveExportTargets({
        platform,
        arch,
        env,
        published: publishedTargets(env),
    });
    const result = exportProject({
        project,
        targets,
        outDir: out ? path.resolve(project.dir, out) : undefined,
        name: name || project.name,
        version: version || project.version,
        playerVersion: project.player || defaultPlayerVersion(env),
        playerOverride: player || null,
        env,
        webDir: env.EFX_WEB_DIR ? path.resolve(env.EFX_WEB_DIR) : undefined,
        pack: (p) => packProject(p),
    });
    log.info(`[efx] exported ${result.outputs.length} target(s); zip ${result.zipSize} bytes`);
    return 0;
}
