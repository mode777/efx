export interface SampleFile {
  /** Resource-root-relative path, e.g. `lib/orbit.ts` or `data/scene.json`. */
  path: string;
  source: string;
}

export interface Sample {
  id: string;
  origin: 'golden' | 'curated';
  title: string;
  category: string;
  description: string;
  /** Authored source shown in the editor. */
  source: string;
  /** Runtime JavaScript when it differs from the authored source. */
  runtime?: string;
  /** Authored language; defaults to JavaScript for older catalog entries. */
  language?: 'javascript' | 'typescript';
  /** Editor entry filename, e.g. `main.ts` or `main.js`. */
  entry?: string;
  /** Read-only sibling modules available to the editor. */
  files?: SampleFile[];
  /** Optional asset-pack URL (relative to the site root) the runner mounts
   *  as the resource root before booting the sample. */
  assets?: string;
}

export interface Catalog {
  generated: boolean;
  goldenCount: number;
  curatedCount: number;
  samples: Sample[];
}
