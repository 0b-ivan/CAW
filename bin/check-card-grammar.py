#!/usr/bin/env python3
"""Checks German card packs against CAW's blank conventions, card by card and pair by pair.

German needs the answer to fit the case, gender and number around a blank. CAW never
inflects answers, so a pack stays correct only if every blank is a nominative slot that
agrees with nothing, and every answer is a complete nominative phrase. This script
enforces both sides and then composes every prompt blank with every answer, the way
web/play/sentence.js does, to catch seam problems.

Card rule for lists: a blank inside a list ("…, X und ___" or "…, ___") takes the case of
whatever governs the whole list. The script walks back through the same sentence, up to the
last . : ? !, and reports a preposition ("aus", "mit", "von") or a case-governing verb
("besteht aus", "braucht", "hilft") there. "Das Internet besteht aus Unterseekabeln, BGP und
___." is caught this way: every answer would have to be dative.

Pair rules (each finding has a severity, "fehler" or "holprig"):
  - doubled punctuation, nested quotes, repeated words, answer already in the prompt
  - article doubling ("die ___" + "Der Server")
  - an answer ending in a comma clause or comma addendum that the prompt continues
    with words ("___ mit Extraschritten"): the closing comma is missing and the
    clause swallows the rest of the prompt
  - a short comma addendum inside a list ("___, ___ und ___"): reads as its own item
  - a plural answer where the prompt announces one singular thing
  - an answer that does not start as a noun phrase in a slot that needs one
  - an infinitive group as answer
  - a German article in an English title slot ("Senior Director of Ein ...")
  - "Der ..." after "beschreiben als": strict grammar wants the accusative
  - "?" or "!" inside closing quotes followed by the prompt's full stop
  - formal "Sie" prompt with an informal "du" answer

Every pair rule reports its hit rate. A rule above NOISY_RATE is flagged as too noisy:
it either finds a systematic problem in a few cards or it is broken.

Usage: check-card-grammar.py CARDS.csv [MORE.csv ...] [--report REPORT.md]
Exit code 1 if any card breaks a rule. Pair findings are warnings for a human to read.
"""

import argparse
import csv
import re
import sys
from pathlib import Path

BLANK = re.compile(r"_{3,}")
MAX_CARD_BYTES = 300  # server/src/packs/CsvPack.h
NOISY_RATE = 0.03  # a pair rule hitting more pairs than this is suspect

# A word before a blank that governs case or demands agreement.
PREPOSITIONS = set("""
    ab an auf aus außer bei bis dank durch für gegen gegenüber hinter in mit nach neben
    ohne seit statt trotz über um unter von vor wegen während zu zwischen laut entlang
    am im ins beim vom zum zur ans aufs fürs ums
""".split())
DETERMINERS = re.compile(
    r"^(der|die|das|den|dem|des|ein|eine|einen|einem|einer|eines|kein\w*|mein\w*|dein\w*|"
    r"sein\w*|ihr\w*|unser\w*|eu[e]?r\w*|jede\w*|diese\w*|jene\w*|welche\w*|alle\w*)$")
# A finite verb right after a blank makes the answer its subject: number must agree.
FINITE_VERBS = set("""
    ist sind war waren wird werden wurde wurden hat haben hatte hatten kann können muss
    müssen soll sollen macht machen ergibt ergeben gehört gehören kam kamen kommt kommen
    läuft laufen bleibt bleiben steht stehen gibt geben
""".split())
# Singular forms of the verbs above, for headings like "Gehört niemals in ein Dockerfile: ___".
SINGULAR_VERBS = {verb for verb in FINITE_VERBS if not verb.endswith("en")}
# Verbs that put their object into the accusative or dative, so a list they govern cannot
# take nominative answers. Prepositions from PREPOSITIONS count as well ("besteht aus").
CASE_VERBS = set("""
    besteht bestehen braucht brauchen hat haben kennt kennen liebt lieben hasst hassen
    nutzt nutzen enthält enthalten kauft kaufen baut bauen sieht sehen findet finden
    verkauft verkaufen betreibt betreiben bietet bieten fordert fordern sucht suchen
    hilft helfen vertraut vertrauen folgt folgen dankt danken gehört gehören glaubt glauben
    widerspricht widersprechen ähnelt ähneln
""".split())
LIST_JOINERS = {"und", "oder", "sowie", "plus"}
RELATIVE_AFTER = re.compile(r"^\s*,\s*(der|die|das|den|dem|deren|dessen|welche\w*)\b")
# Answers must open in the nominative.
OBLIQUE_START = set("""
    einen einem eines dem den des zum zur im am beim vom ihm ihn ihnen mir mich dir dich uns
""".split())
CODE_LIKE = re.compile(r"^[a-z0-9][\w.:/+-]*$")  # kubectl, us-east-1, rm, latest, re:Invent-Merch
SLOT_LEADS = {
    "copula": {"ist", "sind", "war", "waren", "bleibt", "heißt", "wird"},
    "comparison": {"als", "wie"},
    "list": {"und", "oder", "plus", "nur", "zuerst", "dann", "schließlich", "innen", "außen"},
    "adverb": {"grunde", "eigentlich"},  # "ist im Grunde ___": still the copula's predicate
    "title": {"of"},  # English job titles such as "Senior Director of ___"
}

# A comma clause inside an answer: relative pronoun (maybe after a preposition) or a
# subordinating conjunction. Infinitive groups ("…, zu betreiben") are matched separately.
CLAUSE_START = re.compile(
    r",\s+(?:oder\s+)?(?:(?:an|auf|aus|bei|in|mit|von|zu|um|für|über|unter|vor|nach|zwischen)\s+)?"
    r"(?:der|die|das|den|dem|dessen|deren|denen|wo|wohin|dass|weil|wenn|ob|bis|was|wer|wie|"
    r"bevor|damit|indem|warum|weshalb|um|ohne|statt|anstatt|möge)\b")
INFINITIVE_TAIL = re.compile(r"\bzu \w+en$")
# Adverbs that cannot open a noun phrase ("Nie wieder ein Wort darüber").
ADVERB_START = set("nie niemals immer schon gar bald jetzt dann sonst damals".split())
GERMAN_ARTICLE = re.compile(r"^(der|die|das|ein|eine|kein|keine)\b", re.IGNORECASE)
NUMBER_WORD = re.compile(
    r"^(zwei|drei|vier|fünf|sechs|sieben|acht|neun|zehn|elf|zwölf|\w+(zig|hundert|tausend)|\d[\d.]*)$",
    re.IGNORECASE)
# Head nouns ending in -s or -en that are singular, so the plural guess skips them.
SINGULAR_EXCEPTIONS = {"Kubernetes", "DevOps", "Gras", "News", "Anthos", "Patchen", "Hoffen", "Green"}
# A bare adjective with the strong ending -e: "Hartcodierte", "Nächtliche", "Überlappende".
PLURAL_ADJECTIVE = re.compile(r"^[A-ZÄÖÜ][a-zäöüß]+(t|d|ch|ig|en|al|isch|lich|nd)e$")
# Words that end the head noun phrase: "Story Points als Zeiteinheit" -> head "Points".
PHRASE_STOP = set("""
    mit von aus im in auf für als statt ohne bei vom zum zur an am über unter nach seit gegen
    trotz wegen um der die das und
""".split())


def read_cards(path):
    with Path(path).open(encoding="utf-8", newline="") as source:
        rows = list(csv.reader(source, strict=True))
    if not rows or rows[0] != ["typ", "text"]:
        raise SystemExit(f"{path}: header must be typ,text")
    prompts = [text for kind, text in rows[1:] if kind == "b"]
    answers = [text for kind, text in rows[1:] if kind == "w"]
    return prompts, answers


def words(text):
    return re.findall(r"[\w'’+.:/-]+", text)


def slot_kind(before):
    """Names the grammatical slot from the text before a blank."""
    stripped = before.rstrip(" „\"")
    if not stripped:
        return "start"
    if stripped.endswith((":", ".", "!", "?")):
        return "colon" if stripped.endswith(":") else "start"
    if stripped.endswith(","):
        return "list"
    last = words(stripped)[-1].lower() if words(stripped) else ""
    for kind, leads in SLOT_LEADS.items():
        if last in leads:
            return kind
    return "other"


# "Wir haben: ___" or "empfiehlt der Support: ___" still makes the blank the verb's
# accusative object; a colon alone does not free the slot. A clause opened by "was",
# "wie", "wo…" or a relative pronoun ends in its own verb ("Was er gekauft hat: ___")
# and is fine.
OBJECT_VERBS = re.compile(
    r"\b(haben|hat|habe|hatten|bieten|bietet|empfiehlt|empfehlen|braucht|brauchen|"
    r"suchen|sucht|fordern|fordert|finden|findet|sehe|sieht|kaufen|kauft|nutzen|nutzt|"
    r"lieben|liebt|verkaufen|verkauft|entdeckte|entdeckten|empfahl|empfahlen|bekommt|bekommen)\b",
    re.IGNORECASE)
CLAUSE_OPENER = re.compile(
    r"\b(was|wie|wo\w*|wer|warum|wann)\b|,\s*(der|die|das|den|dem|deren|dessen)\b", re.IGNORECASE)


def object_verb_before_colon(before):
    """Returns the verb whose object the blank is, or None."""
    if not before.rstrip().endswith(":"):
        return None
    clause = re.split(r"[.?!]", before.rstrip()[:-1])[-1]
    if CLAUSE_OPENER.search(clause):
        return None
    verb = OBJECT_VERBS.search(clause)
    return verb.group(1) if verb else None


def list_governor(before):
    """Returns the word that governs the case of a list the blank belongs to, or "".

    The blank is in a list if the text before it ends with a comma or a joiner such as
    "und". Then the sentence is searched backwards up to the last . : ? ! for a
    preposition or a case-governing verb. A colon ends the search on purpose: "Drei Dinge:
    Club-Mate, Trotz und ___" starts a fresh nominative list after the colon.
    """
    stripped = before.rstrip(" „\"")
    tokens = words(stripped)
    if not tokens:
        return ""
    if not (stripped.endswith(",") or tokens[-1].lower() in LIST_JOINERS):
        return ""
    sentence = re.split(r"[.:?!]\s", stripped + " ")[-1]
    sentence_words = words(sentence)
    for position in range(len(sentence_words) - 1, -1, -1):
        word = sentence_words[position].strip(".:")
        # Capitalised words are nouns ("Trotz", "Hat") unless they open the sentence.
        if word[:1].isupper() and position > 0:
            continue
        if word.lower() in PREPOSITIONS or word.lower() in CASE_VERBS:
            return word.lower()
    return ""


def check_prompt(text):
    problems = []
    if not BLANK.search(text):
        problems.append("keine Lücke: Antworten würden nur angehängt")
    if len(BLANK.findall(text)) > 3:
        problems.append("mehr als drei Lücken")
    for match in BLANK.finditer(text):
        before, after = text[: match.start()], text[match.end():]
        prev = words(before)[-1].lower() if words(before) else ""
        nxt = words(after)[0].lower() if words(after) else ""
        if before and (before[-1].isalnum() or before[-1] == "-"):
            problems.append("Lücke klebt am Wort davor (Kompositum)")
        if after and (after[0].isalnum() or after[0] == "-"):
            problems.append("Lücke klebt am Wort danach (Kompositum)")
        if before.endswith(" ") and prev in PREPOSITIONS:
            problems.append(f"Präposition „{prev}“ vor der Lücke erzwingt einen Kasus")
        if before.endswith(" ") and DETERMINERS.match(prev):
            problems.append(f"Artikel/Pronomen „{prev}“ vor der Lücke verlangt Genus und Kasus")
        if after.startswith(" ") and nxt in FINITE_VERBS:
            problems.append(f"Verb „{nxt}“ nach der Lücke verlangt Numerus-Kongruenz")
        governor = list_governor(before)
        if governor:
            problems.append(f"Lücke steht in einer Aufzählung, die „{governor}“ regiert: "
                            "Kasus für alle Glieder festgelegt")
        if RELATIVE_AFTER.match(after):
            problems.append("Relativpronomen nach der Lücke verlangt Genus-Kongruenz")
        verb = object_verb_before_colon(before)
        if verb:
            problems.append(f"Doppelpunkt nach „{verb}“: die Lücke ist dessen Objekt "
                            "(Akkusativ), nicht frei im Nominativ")
        if slot_kind(before) == "other":
            problems.append(f"Lücke nach „{prev}“: Slot-Typ unbekannt, von Hand prüfen")
    return problems


def check_answer(text):
    problems = []
    if text != text.strip():
        problems.append("Leerzeichen am Rand")
    if re.search(r"[.!?;,:]$", text):
        problems.append("Satzzeichen am Ende (CAW streicht es nur vor Satzzeichen)")
    first = text.split()[0].rstrip(",") if text.split() else ""
    if first[:1].islower() and not CODE_LIKE.match(first):
        problems.append("beginnt klein, ist aber kein Befehl oder Bezeichner")
    if first.lower() in OBLIQUE_START:
        problems.append(f"beginnt mit „{first}“: kein Nominativ")
    if text.count("„") != text.count("“"):
        problems.append("Anführungszeichen nicht geschlossen")
    if BLANK.search(text):
        problems.append("Antwort enthält eine Lücke")
    if len(text.encode("utf-8")) > MAX_CARD_BYTES:
        problems.append("länger als 300 Bytes")
    return problems


# ---------------------------------------------------------------- answer shape helpers


def without_quotes(text):
    """Replaces quoted passages, so commas and colons inside „…“ do not count."""
    return re.sub(r"„[^“]*“", "„…“", text)


def addendum(answer):
    """Returns the comma addendum of an answer: "Route-53-Propagation, angeblich" -> "angeblich".

    Decimal commas ("4,2 GB") and commas inside quotes are not addenda.
    """
    plain = re.sub(r"(?<=\d),(?=\d)", "", without_quotes(answer))
    if "," not in plain:
        return ""
    return plain.split(",", 1)[1].strip()


def ends_in_clause(answer):
    """True if the answer carries a comma clause: relative, conjunction or infinitive group."""
    plain = without_quotes(answer)
    return bool(CLAUSE_START.search(plain)) or ("," in plain and bool(INFINITIVE_TAIL.search(plain)))


def looks_plural(answer):
    """Rough guess whether an answer is a plural noun phrase. Misses are fine, false hits are not."""
    if answer.startswith("„"):
        return False
    head_part = without_quotes(answer).split(",")[0]
    tokens = head_part.split()
    if not tokens:
        return False
    first = tokens[0].lower()
    if NUMBER_WORD.match(first) and first not in ("1", "eins"):
        return True
    if first == "noch" and len(tokens) > 1 and tokens[1] == "mehr":
        return True
    if GERMAN_ARTICLE.match(first) or first in ("was", "wer", "jemand", "etwas"):
        return False
    if " und " in head_part:
        return True  # "Neustart und Stoßgebet" is two things
    head = tokens[0]
    for token in tokens:
        if token.lower() in PHRASE_STOP:
            break
        head = token
    head = re.split(r"[-/]", head)[-1]
    if head in SINGULAR_EXCEPTIONS or head.isupper():
        return False
    if re.search(r"[^su]s$", head):  # Tests, Logs, Microservices; not Kubernetes, Bus
        return True
    # Bare adjective + noun with a strong "-e" ending: "Hartcodierte Credentials".
    if len(tokens) > 1 and PLURAL_ADJECTIVE.match(tokens[0]) and not re.search(r"(ung|heit|keit|ion|ität)$", head):
        return True
    return len(tokens) == 1 and head.endswith("en")  # Zeitzonen, Egress-Kosten


# ---------------------------------------------------------------- pair rules


def strip_end_dot(answer, following):
    """Same rule as stripEndDot in web/play/sentence.js."""
    if following and following[0] in ".!?":
        return re.sub(r"[.!?]$", "", answer)
    return answer


def compose(prompt, index, answer):
    """Fills blank `index` with the answer and the other blanks with a neutral stand-in."""
    pieces = BLANK.split(prompt)
    out = [pieces[0]]
    for i, following in enumerate(pieces[1:]):
        out.append(strip_end_dot(answer, following) if i == index else "Platzhalter")
        out.append(following)
    return "".join(out)


def seam_rules(prompt, index, answer):
    """The original seam checks: punctuation, quotes, repeated words."""
    pieces = BLANK.split(prompt)
    sentence = compose(prompt, index, answer)
    findings = []
    if re.search(r"(?<!\.)[.!?:,;]\s*[.:,;]", sentence.replace("...", "…")):
        findings.append(("fehler", "doppelte Satzzeichen"))
    if re.search(r"[?!]“\s*\.", sentence):
        findings.append(("holprig", "Frage- oder Ausrufezeichen im Zitat, danach noch ein Punkt"))
    before = "".join(pieces[: index + 1])
    if before.count("„") - before.count("“") > 0 and "„" in answer:
        findings.append(("fehler", "verschachtelte Anführungszeichen"))
    left = words(before)
    right = words(pieces[index + 1])
    answer_words = words(answer)
    if left and answer_words and left[-1].lower() == answer_words[0].lower():
        findings.append(("holprig", f"Wortdopplung „{left[-1]}“"))
    if right and answer_words and right[0].lower() == answer_words[-1].lower():
        findings.append(("holprig", f"Wortdopplung „{right[0]}“"))
    if len(answer_words) <= 3 and re.search(r"(?<!\w)" + re.escape(answer.lower()) + r"(?!\w)", prompt.lower()):
        findings.append(("holprig", "Antwort steht schon in der Frage"))
    return findings


def article_rules(before, answer):
    """A determiner before the blank plus an answer that brings its own: "die Der Server"."""
    prev = words(before)[-1].lower() if words(before) else ""
    first = answer.split()[0].lower() if answer.split() else ""
    if before.endswith(" ") and DETERMINERS.match(prev) and DETERMINERS.match(first):
        return [("fehler", f"Artikel-Dopplung „{prev} {first}“")]
    return []


def continuation_rules(after, answer):
    """The answer's comma clause or addendum meets prompt text that is not punctuation."""
    rest = after.lstrip()
    if not addendum(answer) or not after.startswith(" ") or not rest:
        return []
    if not (rest[0].isalnum() or rest[0] == "="):
        return []
    next_word = rest.split()[0]
    clause = ends_in_clause(answer)
    if next_word in ("und", "oder"):
        # "…, das noch nie jemand angeschaut hat und Tabs": comma missing, and the next item
        # often reads as part of the clause. Short addenda are left to list_rules.
        if clause:
            return [("holprig", "Nebensatz der Antwort vor „und“ nicht mit Komma geschlossen")]
        if len(addendum(answer).split()) > 2:
            return [("holprig", "Komma-Zusatz der Antwort vor „und“ nicht geschlossen")]
        return []
    if clause:
        return [("fehler", f"Nebensatz der Antwort verschluckt den Folgetext „{next_word} …“")]
    return [("fehler", f"Komma-Zusatz der Antwort kippt in den Folgetext „{next_word} …“")]


def list_rules(before, after, answer):
    """A short addendum ("Kubernetes, ganz ehrlich") inside a list reads as its own item."""
    in_list = before.rstrip().endswith(",") or after.startswith((",", " und "))
    tail = addendum(answer)
    if in_list and tail and not ends_in_clause(answer) and len(tail.split()) <= 2:
        return [("holprig", f"Kurzzusatz „{tail}“ liest sich in Aufzählung oder Kommakette als eigenes Glied")]
    return []


def number_rules(before, answer):
    """The prompt announces exactly one thing, the answer is plural."""
    clause = re.split(r"[.!?]\s+", before.rstrip())[-1]
    if not clause.endswith(":") or not looks_plural(answer):
        return []
    clause_words = words(clause)
    if clause_words and clause_words[0].lower() in SINGULAR_VERBS:
        return [("holprig", f"Singular-Verb „{clause_words[0]}“ bekommt eine Plural-Antwort als Subjekt")]
    if re.search(r"\b(dieser|diese|der|die|das|den) eine[nmr]?\s+\w+\s*:$", clause):
        return [("holprig", "Frage kündigt genau eine Sache an, Antwort ist Plural")]
    return []


def phrase_rules(kind, answer):
    """Slots inside a sentence need a noun phrase; colon and start slots tolerate more."""
    findings = []
    first = answer.split()[0].lower() if answer.split() else ""
    if kind not in ("colon", "start") and first in ADVERB_START:
        findings.append(("fehler", f"Antwort beginnt mit dem Adverb „{answer.split()[0]}“, keine Nominalphrase"))
    plain = without_quotes(answer)
    if INFINITIVE_TAIL.search(plain) and "," not in plain and not GERMAN_ARTICLE.match(first):
        findings.append(("holprig", "Infinitivgruppe als Antwort"))
    if kind == "title" and GERMAN_ARTICLE.match(first):
        findings.append(("holprig", "deutscher Artikel im englischen Titel („of Ein …“)"))
    return findings


def case_rules(before, answer):
    """ "lässt sich beschreiben als Der Praktikant": the als-phrase refers to an accusative."""
    if re.search(r"\b(beschreiben|bezeichnen|nennen)\s+als\s*$", before) and re.match(r"^Der\b", answer):
        return [("holprig", "„als“ nach „beschreiben“ verlangt streng genommen Akkusativ („den …“)")]
    return []


def register_rules(prompt, answer):
    """Formal "Sie" in the middle of a prompt, informal "du" in the answer (quotes excepted)."""
    formal = re.search(r"[^.!?:]\s+Sie\b", prompt)
    informal = re.search(r"\b(du|dich|dir|dein\w*)\b", without_quotes(answer))
    if formal and informal:
        return [("holprig", f"Frage siezt, Antwort duzt („{informal.group(0)}“)")]
    return []


def check_pair(prompt, index, answer):
    pieces = BLANK.split(prompt)
    before = "Platzhalter".join(pieces[: index + 1])
    after = pieces[index + 1]
    findings = seam_rules(prompt, index, answer)
    findings += article_rules(before, answer)
    findings += continuation_rules(after, answer)
    findings += list_rules(before, after, answer)
    findings += number_rules(before, answer)
    findings += phrase_rules(slot_kind(before), answer)
    findings += case_rules(before, answer)
    findings += register_rules(prompt, answer)
    return compose(prompt, index, answer), findings


# ---------------------------------------------------------------- report


def rule_name(problem):
    """Groups findings that quote a specific word ("Wortdopplung „x“") under one rule."""
    return re.sub(r"„[^“]*“", "„…“", problem)


def pair_section(pair_findings, pairs):
    """A table of hit rates per rule, then per rule the prompts involved with examples."""
    by_rule = {}
    for severity, problem, prompt, answer, sentence in pair_findings:
        by_rule.setdefault((severity, rule_name(problem)), []).append((prompt, answer, sentence))
    ordered = sorted(by_rule.items(), key=lambda item: -len(item[1]))
    lines = ["| Schwere | Regel | Paare | Anteil | Schwarze Karten | Weiße Karten |",
             "|---|---|---|---|---|---|"]
    for (severity, rule), hits in ordered:
        rate = len(hits) / pairs
        noisy = " **zu laut**" if rate > NOISY_RATE else ""
        lines.append(f"| {severity} | {rule}{noisy} | {len(hits)} | {rate:.2%} | "
                     f"{len({hit[0] for hit in hits})} | {len({hit[1] for hit in hits})} |")
    for (severity, rule), hits in ordered:
        lines += ["", f"### [{severity}] {rule} ({len(hits)} Paare)", ""]
        per_prompt = {}
        for prompt, answer, sentence in hits:
            per_prompt.setdefault(prompt, []).append(sentence)
        for prompt, sentences in sorted(per_prompt.items(), key=lambda item: -len(item[1])):
            lines.append(f"- {prompt} — {len(sentences)} Paare, z. B.: {sentences[0]}")
            if len(sentences) <= 5:
                lines += [f"    - {sentence}" for sentence in sentences[1:]]
    return lines


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("csv", nargs="+")
    parser.add_argument("--report", help="write a Markdown report here")
    args = parser.parse_args()

    prompts, answers = [], []
    for path in args.csv:
        more_prompts, more_answers = read_cards(path)
        prompts += more_prompts
        answers += more_answers

    card_errors = []
    for text in prompts:
        card_errors += [("schwarz", text, problem) for problem in check_prompt(text)]
    for text in answers:
        card_errors += [("weiß", text, problem) for problem in check_answer(text)]
    seen = {}
    for text in prompts + answers:
        key = re.sub(r"\W+", " ", text.lower()).strip()
        if key in seen:
            card_errors.append(("doppelt", text, f"gleich wie „{seen[key]}“"))
        seen[key] = text

    pairs, pair_findings = 0, []
    for prompt in prompts:
        for index in range(len(BLANK.findall(prompt))):
            for answer in answers:
                pairs += 1
                sentence, findings = check_pair(prompt, index, answer)
                pair_findings += [(severity, problem, prompt, answer, sentence) for severity, problem in findings]

    slot_counts = {}
    for prompt in prompts:
        for match in BLANK.finditer(prompt):
            kind = slot_kind(prompt[: match.start()])
            slot_counts[kind] = slot_counts.get(kind, 0) + 1
    errors = sum(1 for finding in pair_findings if finding[0] == "fehler")

    lines = [
        "# Grammatikprüfung der Karten",
        "",
        f"- Schwarze Karten: {len(prompts)}, Lücken: {sum(slot_counts.values())}",
        f"- Weiße Karten: {len(answers)}",
        f"- Geprüfte Paare aus Lücke und Antwort: {pairs}",
        "- Slot-Typen: " + ", ".join(f"{k} {v}" for k, v in sorted(slot_counts.items())),
        f"- Regelverstöße einzelner Karten: {len(card_errors)}",
        f"- Auffällige Paare: {len(pair_findings)} (Fehler {errors}, holprig {len(pair_findings) - errors})",
        "",
        "## Regelverstöße einzelner Karten",
        "",
    ]
    lines += [f"- [{kind}] {text} — {problem}" for kind, text, problem in card_errors] or ["Keine."]
    lines += ["", "## Auffällige Paare", ""]
    lines += pair_section(pair_findings, pairs) if pair_findings else ["Keine."]
    report = "\n".join(lines) + "\n"
    if args.report:
        Path(args.report).write_text(report, encoding="utf-8")
    print("\n".join(lines[:9]))
    for kind, text, problem in card_errors:
        print(f"FEHLER [{kind}] {text} — {problem}", file=sys.stderr)
    return 1 if card_errors else 0


if __name__ == "__main__":
    sys.exit(main())
