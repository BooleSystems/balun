# Rules for working on Balun

Branches, versions and releases are in [CONTRIBUTING.md](CONTRIBUTING.md).

## Translations

- `README.md` and `CHANGELOG.md` have translations in `translations/` (pt-BR,
  es, zh-CN, hi, fr). The website builds its translated pages from them. The
  other documents stay English. The English file is always the source.
- **Translate before pushing** (owner's rule): before any push to `current` or
  `stable`, every change to `README.md` and `CHANGELOG.md` is translated into
  all the other languages. `nightly` has no such duty.
- A translation starts with `<!-- translation-source-sha256: HASH -->`, the
  first 16 characters of the SHA-256 of the English file it was made from
  (`sha256sum README.md | cut -c1-16`). Change the stamp only after
  translating the change. The website shows a translation only when the stamp
  matches.
- The CHANGELOG is stamped entry by entry, so a new release only needs its
  new entry translated. Each translated entry (and the preamble) has the line
  `<!-- entry-sha256: HASH -->` above it: the first 16 characters of the
  SHA-256 of the English entry, from its `## ` line to the next one, without
  leading or trailing blank space. The website shows an entry without a
  matching translation in English.
- A translation keeps the structure of the source (same headings in the same
  order), keeps code and commands as they are, and has links relative to
  `translations/`. The line of language links under the title stays.
- The release workflow may only change package manifests on `stable`. If a
  release edits `README.md` (the status table), translate that edit too.
