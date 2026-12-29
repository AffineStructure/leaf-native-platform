# Release checklist

This initial release is available for review. No license has been selected.
Review authorship, provenance and licensing before distributing new releases.

## Included

- The C platform, Windows CE adapter, mixer, synthetic example, tests, file checks and
  a continuous integration workflow.
- The SH-4 test entry point is specific to Linux user-mode emulation. It
  exercises the same mixer as the native host tests.

## Keep private

Keep application integrations, private platform code, third-party source,
compiled games, firmware, maps, cartridges, saves, metadata tables, screenshots,
audio, session logs, SSH configuration and host paths out of this history.
Keep any future adapters in a separate review until their provenance is clear.

## Before a release

1. Review the commit tree, author metadata, all branches and every tag. The
   automated allowlist and text patterns are a first pass. Inspect each file
   and any changes to the allowlist.
2. Review licensing and authorship. Keep the workflow permissions narrow and
   pin actions to reviewed revisions.
3. In a disposable clean clone run `make check` and `make test-sh4`. Review
   build warnings and confirm the test programs need no external inputs.
4. Create a source archive from a reviewed commit. Extract it in a new
   directory and run `make check` again. Confirm it has no generated objects,
   private data, links or credentials.
5. Check the target repository, branch, visibility and release notes.
