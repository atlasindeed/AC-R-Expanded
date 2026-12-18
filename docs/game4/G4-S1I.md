# S1I — Foundry studies and initial provenance inventory

Private development milestone following S1H. The Foundry checkpoint is
780fc31bac7de819750b6e4f2b7a3665941c15a0. No gameplay code was changed.

## Inspect or rebuild

    python3 tools/foundry/build.py ../art
    python3 tools/foundry/check.py ../art
    python3 -B tools/provenance/test_gate.py
    python3 tools/provenance/audit.py --inventory ../art ../ledger.csv
    python3 tools/provenance/audit.py --stage ../art

The final command must currently fail. Run from a full Git checkout for the
ledger. The generator and viewer work without Git or network access. Open
index.html in a WebGL browser, pick a preset, change slots, drag to rotate,
scroll to zoom, or inspect a selected module. OBJ files share enamel.mtl,
Z up, -Y forward. Exterior origins share the assembly datum. Internals use
local origin. No imported art, original catalog names or disc dumps are
inputs. The geometric palette and manufacturer labels are provisional.

## Scope of the art pass

The table capacities in docs/research/recomp/mapping/parts-tables.md and
tools/acr_import/acr_parts_moa.c total 243 with options. Remove hand zero
and three known dummy legs (15,25,29 per mapping/stat-block.md). This leaves
239 study positions. docs/MOA-M12.md reports 187 imported entries, including
options per docs/DEVELOPING.md. The remaining 52 surplus positions need
reconciliation. In particular, upper bounds are table spacing, not proof
of content. Candidate ordinal is a private planning aid only. It does not
certify a role, a part count across games or a final equipment ID.

The studies share procedural templates. Some differ primarily by proportions.
Vertex uniqueness does not measure artistic independence. All require review.
Prioritize the four locomotion families and visible frame parts for silhouette
diversity. Next obtain a metadata-only list of valid slots and broad functions,
then retire empty positions and redesign incorrect matches. Review with a
front, side, back and three-quarter view. Record functional fit and attach
points, rig, test movement, author UVs and surfaces and integrate the standalone
loader. These are static colored components, without rigging, validated joint
clearance, UV textures or runtime integration. Components may intersect.
The viewer hides hand and blade on integrated arms and boosters on tracks.
It is a review tool, not a fit validator.

## Initial audit findings

* No root license was found. Trace upstream permissions before reuse.
* reference/ac1recomp/LICENSE names PolyForm Noncommercial 1.0.0 with
  exclusions. Quarantine this tree and investigate any code carried into
  runtime before a supported release. Its presence alone does not establish
  that the entire project is under those terms.
* reference/ac1_re contains an MIT notice. CMake uses its mission code in
  test_ac1_reference. Confirm scope per file. src/third_party/cgltf and
  jsmn carry MIT notices. Preserve required notices. Pinned SDL 3.2.30
  comes from the separate offline dependency tree and needs its own
  distribution review including bundled dependencies.
* CMake links acr_import_lib into armored-corer. main.c attempts demo_load
  before Game IV startup. career_ui.c requires imported stage files and
  acr_gen1_career.c validates MoA hand aliases. Separate these runtime
  dependencies before standalone acceptance. Source markers merely flag
  review candidates. They cannot determine copyright or lineage.
* The CSV inventories tracked working tree files and top-level art outputs.
  It is conservative triage. No binary dependency closure, archive internals,
  build-generated code, Git history or external research clearance is implied.
  The standalone staging gate accepts only exact reviewed paths and SHA-256
  values with original or licensed status and evidence. Review notices and
  transitive inputs before adding entries. Integrating this gate into future
  public packaging remains open. Private recovery packages are excluded.
