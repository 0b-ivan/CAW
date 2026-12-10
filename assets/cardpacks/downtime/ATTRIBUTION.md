# Downtime — source and rights

**Based on:** “Cards Against Downtime” by Paessler AG (2017; Paessler GmbH since 2024), a printed
give-away deck for PRTG users (20 black, 97 white cards).

**License: none.** The original was published without a license, and Paessler
has not given consent to use, adapt or translate it. A 2019 question in the
Paessler knowledge base went unanswered; the contact Paessler names for the deck
is thegameagainstdowntime@paessler.com. The project owner decided on 2026-12-10
to include the adaptation anyway and to ask for consent afterwards (issue #68).
If Paessler objects, this folder is removed.

**Changes by CAW:**

- Every card was rewritten in German, not translated: ops jargon stays English
  (Root Cause, Out of Scope, Change Advisory Board), references are German
  (Club-Mate, SAP, Teams).
- Black cards were reshaped so every white card fits every blank: each blank is
  a nominative slot followed directly by punctuation, checked by
  `bin/check-card-grammar.py`.
- Cards about real people, minors, interns or living animals were replaced;
  three white cards are new, so the deck has 100 white cards.
- `jokers.txt` (CAW's joker selection) is new.

Not affiliated with or endorsed by Paessler AG. The Paessler and PRTG names and
logos are not used as branding.

**Content:** adult humour (sex, death, bodily functions). The pack is opt-in
(`defaultSelected: false`).
