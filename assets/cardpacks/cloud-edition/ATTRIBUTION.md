# Cloud Edition — source and license

**Based on:** “Cards Against the Cloud” by Geisersoft (www.geisersoft.com),
https://github.com/michaelgeiser/cards-against-the-cloud/
(black and white card PDFs dated 2026-08-11: 100 black, 450 white cards).

**License:** [Creative Commons Attribution 4.0 International (CC BY 4.0)](https://creativecommons.org/licenses/by/4.0/).
CAW releases its adaptation and its own cards under the same license.

**Changes by CAW (required by CC BY 4.0):**

- Every card was localised into German, not translated: ops jargon stays English
  (On-Call, FinOps, Prod), settings are German company life (DATEV, Betriebsrat,
  NIS2). Most cards were then rewritten from scratch for shorter text and more
  shock value; topics and the 100/450 structure come from the original.
- White cards 451–528 are CAW's own cards (current AWS topics, Claude, GPT,
  vibe coding) and have no counterpart in the original.
- Black cards were reshaped so every white card fits every blank: each blank is
  a nominative slot followed directly by punctuation. `bin/check-card-grammar.py`
  enforces this; see `docs/cardpacks/CLOUD-EDITION.md`.
- `jokers.txt` (CAW's joker selection) is new.

Not affiliated with or endorsed by Geisersoft. The Geisersoft name and logo are
excluded from the license and are not used as branding. The original deck is a
parody of Cards Against Humanity; no affiliation with Cards Against Humanity.

**Content:** adult humour (sex, death, bodily functions). The pack is opt-in
(`defaultSelected: false`). It contains no minors, no animals in sexual context
and no sexual content about real people.
