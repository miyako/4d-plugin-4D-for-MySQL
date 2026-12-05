# Agent instructions

The canonical native-plugin pipeline source is the pinned submodule
`4d-plugin-template/`. Read [`4d-plugin-template/SKILL.md`](4d-plugin-template/SKILL.md)
before creating or updating build, version or release workflows, and run the
generator and its `--check` from that exact pin, not from a downloaded `main`.

Project-specific rules:

- The public interface is the 28 commands of the 2004 *4D For MySQL
  Reference Guide*. Do not add commands, constants, Objects or Collections.
- Command semantics live in `mysql/core/engine.cpp` (SDK-independent) and
  are tested natively; `mysql/mysql-4dplugin.cpp` only converts values.
- Every behavior the manual leaves open is recorded in
  `docs/compatibility-matrix.md`. Change the document with the behavior.
- MariaDB Connector/C, zlib and (macOS) OpenSSL are linked statically: the
  owner's decision, using the pipeline's static dependency profile in
  `.github/plugin-pipeline.json`. Do not reintroduce a shared library. See
  `docs/licensing.md` before changing components, versions or notices; a new
  linked library needs a declared component and a notice.
- Workflows and helpers under `.github/` and `scripts/` are generated. Do not
  hand-edit them; regenerate from the pinned template and run `--check`:
  `python3 4d-plugin-template/scripts/generate_plugin_pipeline.py --config .github/plugin-pipeline.json --output . --check`
