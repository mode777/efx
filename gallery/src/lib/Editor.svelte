<script lang="ts">
  import { onMount } from 'svelte';
  import type { SampleFile } from './catalog';

  let {
    value,
    onChange,
    dts,
    language = 'javascript',
    files = [],
    onReady,
  }: {
    value: string;
    onChange: (v: string) => void;
    dts: string;
    language?: 'javascript' | 'typescript';
    files?: SampleFile[];
    onReady?: (transpile: () => Promise<string>) => void;
  } = $props();

  const MONACO_VERSION = '0.52.2';
  const MONACO_BASE = `https://cdn.jsdelivr.net/npm/monaco-editor@${MONACO_VERSION}/min/vs`;

  let host: HTMLDivElement | undefined = $state();
  let editor: any = $state(null);
  let monacoApi: any = $state(null);
  let fallback = $state(false);

  // Models created for this editor, keyed by URI, so a sample switch can
  // dispose the previous sample's read-only dependency models.
  const modelUris = new Set<string>();

  function mainPath(lang: 'javascript' | 'typescript'): string {
    return lang === 'typescript' ? 'main.ts' : 'main.js';
  }

  function fileLanguage(path: string): string {
    return path.endsWith('.json') ? 'json' : 'typescript';
  }

  function ensureModel(path: string, source: string, lang: string): any {
    const api = monacoApi;
    const uri = api.Uri.parse(`file:///${path}`);
    let model = api.editor.getModel(uri);
    if (!model) {
      model = api.editor.createModel(source, lang, uri);
    } else {
      if (model.getLanguageId() !== lang) api.editor.setModelLanguage(model, lang);
      if (model.getValue() !== source) model.setValue(source);
    }
    modelUris.add(uri.toString());
    return model;
  }

  function syncModels(
    lang: 'javascript' | 'typescript',
    deps: SampleFile[],
    source: string
  ): void {
    const api = monacoApi;
    const ed = editor;
    if (!api || !ed) return;

    const wanted = new Set<string>();
    for (const file of deps) {
      const model = ensureModel(file.path, file.source, fileLanguage(file.path));
      wanted.add(model.uri.toString());
    }

    const main = ensureModel(mainPath(lang), source, lang);
    wanted.add(main.uri.toString());
    if (ed.getModel() !== main) ed.setModel(main);

    for (const uri of [...modelUris]) {
      if (wanted.has(uri)) continue;
      api.editor.getModel(api.Uri.parse(uri))?.dispose();
      modelUris.delete(uri);
    }
  }

  async function transpileCurrent(): Promise<string> {
    const api = monacoApi;
    const model = editor?.getModel();
    if (!api || !model) throw new Error('TypeScript compiler is not available');
    if (model.getLanguageId() !== 'typescript') return model.getValue();

    const worker = await api.languages.typescript.getTypeScriptWorker();
    const client = await worker(model.uri);
    const result = await client.getEmitOutput(model.uri.toString());
    const js = (result.outputFiles ?? []).find((file: any) => file.name.endsWith('.js'));
    if (!js || typeof js.text !== 'string' || js.text.length === 0) {
      throw new Error('TypeScript produced no JavaScript');
    }
    return js.text;
  }

  function loadMonaco(): Promise<any> {
    return new Promise((resolve, reject) => {
      const w = window as any;
      if (w.monaco) {
        resolve(w.monaco);
        return;
      }
      const start = () => {
        w.require.config({ paths: { vs: MONACO_BASE } });
        w.require(['vs/editor/editor.main'], () => resolve(w.monaco), reject);
      };
      const existing = document.getElementById('monaco-loader') as HTMLScriptElement | null;
      if (existing) {
        existing.addEventListener('load', start);
        existing.addEventListener('error', () => reject(new Error('monaco cdn failed')));
        return;
      }
      const script = document.createElement('script');
      script.id = 'monaco-loader';
      script.src = `${MONACO_BASE}/loader.js`;
      script.onload = start;
      script.onerror = () => reject(new Error('monaco cdn failed'));
      document.head.appendChild(script);
      window.setTimeout(() => {
        if (!w.monaco) reject(new Error('monaco load timed out'));
      }, 8000);
    });
  }

  onMount(() => {
    let cancelled = false;
    loadMonaco()
      .then((monaco) => {
        if (cancelled || !host) return;
        monacoApi = monaco;

        const ts = monaco.languages.typescript;
        ts.javascriptDefaults.addExtraLib(dts, 'efx.d.ts');
        ts.typescriptDefaults.addExtraLib(dts, 'efx.d.ts');
        ts.javascriptDefaults.setCompilerOptions({
          target: ts.ScriptTarget.ES2020,
          allowNonTsExtensions: true,
          lib: ['es2020', 'dom'],
        });
        ts.typescriptDefaults.setCompilerOptions({
          target: ts.ScriptTarget.ES2020,
          module: ts.ModuleKind.CommonJS,
          moduleResolution: ts.ModuleResolutionKind.NodeJs,
          esModuleInterop: true,
          resolveJsonModule: true,
          allowNonTsExtensions: true,
          strict: true,
          lib: ['es2020'],
        });
        ts.javascriptDefaults.setDiagnosticsOptions({
          noSemanticValidation: false,
          noSyntaxValidation: false,
        });
        ts.typescriptDefaults.setDiagnosticsOptions({
          noSemanticValidation: false,
          noSyntaxValidation: false,
        });

        const lang = language === 'typescript' ? 'typescript' : 'javascript';
        const main = ensureModel(mainPath(language), value, lang);
        editor = monaco.editor.create(host, {
          model: main,
          theme: 'vs-dark',
          automaticLayout: true,
          minimap: { enabled: false },
          fontSize: 13,
          lineNumbers: 'on',
          scrollBeyondLastLine: false,
          tabSize: 4,
        });
        editor.onDidChangeModelContent(() => onChange(editor.getValue()));
        syncModels(language, files, value);
        onReady?.(transpileCurrent);
      })
      .catch(() => {
        if (!cancelled) fallback = true;
      });
    return () => {
      cancelled = true;
      editor?.dispose?.();
      const api = monacoApi;
      if (api) {
        for (const uri of [...modelUris]) {
          api.editor.getModel(api.Uri.parse(uri))?.dispose();
        }
        modelUris.clear();
      }
    };
  });

  // Keep models in sync when the parent selects another sample or resets the
  // editor. The effect also tracks value so programmatic resets update the
  // attached main model.
  $effect(() => {
    if (!monacoApi || !editor) return;
    syncModels(language, files, value);
  });

  // Keep the editor in sync when the parent replaces the value (select/reset)
  // without clobbering in-progress typing.
  $effect(() => {
    const v = value;
    if (editor && editor.getValue() !== v) {
      editor.setValue(v);
    }
  });
</script>

{#if fallback}
  <textarea
    class="fallback"
    spellcheck="false"
    value={value}
    oninput={(e) => onChange((e.currentTarget as HTMLTextAreaElement).value)}
  ></textarea>
{:else}
  <div class="editor" bind:this={host}></div>
{/if}

<style>
  .editor,
  .fallback {
    width: 100%;
    height: 100%;
  }

  .fallback {
    resize: none;
    border: 0;
    outline: none;
    background: #0b1020;
    color: var(--efx-text);
    font-family: var(--efx-mono);
    font-size: 13px;
    padding: 10px;
    tab-size: 4;
  }
</style>
