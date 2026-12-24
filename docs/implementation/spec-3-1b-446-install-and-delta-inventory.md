---
title: 'Story 3.1b: the 446 install, and one reviewed list of what the patch changed'
type: 'chore'
created: '2026-12-22'
status: 'done'
baseline_commit: '7272b5a8b2563baebfe80bbd424c555af47c43e8'
route: 'dispatch'
review_loop_iteration: 1
context: ['{project-root}/OpenFS98/AGENTS.md', '{project-root}/OpenFS98/docs/building.md']
---

<frozen-after-approval reason="human-owned intent — do not modify unless human renegotiates">

## Intent

**Problem:** The static half of Story 3.1 exists (`p31/`). The install, its catalogue entry and the repository documents do not. The list of changed functions has known errors, and Story 3.3 would inherit them.

**Approach:** Make the 446 tree from the reference CD's install plus `fs98pat1.exe`. Turn p31's results into one reviewed table. Every later story reads that table.

## Boundaries & Constraints

**Always:**
- The reference is our reference CD plus the English `fs98pat1.exe` (SHA-256 `cd75e73e…`). The Japanese ISO is for static comparison only.
- Work in a new private prefix and game tree.
- Each row of the table names its evidence: *same code*, *seen by the second check*, or *read*. A row that nobody read says so.
- An artefact is recorded as one, not deleted.

**Ask First:**
1. **Run the patch program, or copy its files?** The INF only copies files. *Recommendation: both, once.* Compare the results, then use the copy. If the program does not run under wine, use the copy and list "installer not verified" as an open item in `docs/building.md`.
2. **The `AGENTS.md` line** that names the 446 install in the pressing pitfall. Agents may not edit it. *Recommendation: the user adds the sentence this story drafts.*
3. **Must all of CONTROLS' added pieces be read now?** About 170 of 229 were classed by shape. *Recommendation: no. List each with its address and "not read"; Story 3.5 reads them.* The recorder of 3.3 only needs their addresses.

**Never:**
- Touch the shared prefix, the staged game or `orig/`.
- Change source, a harness or a build step.
- Stage or commit.

**Decided (2026-12-22, user):** approved at Checkpoint 1, with every Ask First recommendation above.

</frozen-after-approval>

## What must be reconciled

| Module | p31's statement | Now | Left to do |
| --- | --- | --- | --- |
| HG2D | 8 "reference only" functions assumed to be artefacts | **All 8 are.** The matcher started a 446 function 0x80 or 0x84 bytes away from the jump table it belongs to. The second check shows each table (`p32/tools/pins.json`) | retain as artefacts |
| HG2D | `0x2078c6b0`, reference only | real: one table entry takes the added `0x2079d440` | keep |
| CONTROLS | `THROTTLE1..4_SET` | the JSON pairs them with `0x2067ab29`, `ab95`, `ac01`, `ac6d`. The event table shows `0x20679f65`, `0x2067a03f`, `a119`, `a1f3`; p31's text already said so | use the text |
| CONTROLS | `throttle_set` `0x20678169` paired with `0x2067ac98` | wrong: that is the new magneto clamp | removed; and one added |
| CONTROLS | `0x20674af6`, `0x206750ca`, `0x206725f5` changed | boundary artefacts | mark |
| CONTROLS | engine field finder `0x20676e3f`, two parts | inferred | read both |
| MULTIP | `0x20859f30`, reference only | real: MULTI-7 fixed. It is in no list of "changed code", so the first harness draft missed it | keep as *reference* |
| MULTIP | `0x20852cf0` | data decoded as code | mark |
| MULTIP | `0x208539f0`, `0x208560e0`, `0x20859cb0` unnamed; `0x20851410`, `0x208519d0` not confirmed | open | name them |
| MAIN | `0x207e1b80` unnamed | open | name it |
| MAIN | `main_kb_trim` is `0x207f1ad0`; `0x207f1a80` is new | confirmed by reading. A chance match suggests the opposite | keep |
| HOST | `0x412420`, `0x414510`, `0x4149a0`, reference only | real: they call the added `0x4122a0` | keep as *reference* |
| Gauges | BKRADAP: `0x211d1070` merged into `0x211d1020` | not rechecked here | read |
| Data only | MAIN's word and code pointer, CRGCNTRL's fields, others in `p32/log/datadiff.txt` | measured | rows of kind *data* |

## Code Map

- `/media/steve/Data/openfs98/p31/`: `delta-*.md`, `json/`, `catalogue.md`, `tools/fsdelta.py`.
- `/media/steve/Data/openfs98/p32/`: `orig446/` (link tree), `tools/check_layout.py`, `tools/pins.json`, `log/datadiff.txt`.
- `tools/pressing_catalogue.py`, `tools/extract.sh`, `docs/building.md` ("Which CD"), `docs/modules/`.

## Tasks & Acceptance

- [x] `tools/extract_446.sh ORIG PATCH OUT`: unpack, lay over, rename by the INF. It refuses a patch with another checksum.
- [x] The install in the private prefix, and its catalogue entry. Which-CD text with bases.
- [x] `tools/delta_446.tsv`: module, kind (*code, reference, data, added, removed, artefact*), 418 address, 446 address, name, evidence, story. And, where they apply:
  - *entries*: other places where the function is entered (a jump into it, a table entry);
  - *callers*: for a removed function, the functions that called it, and what they do now;
  - *owner*: for a data row, the function that owns or reads the data;
  - *readme*: the item of the patch's readme it belongs to, or "none".
- [x] Each rejected pairing of the matcher stays as an *artefact* row, with the right pairing beside it: the 12 pinned pairings and the boundary artefacts above.
- [x] Delta maps in `docs/modules/<name>.md`, generated from the table where possible. Gauges in `gauges.md`.
- [x] A small checker. **Complete means:** every entry of this union, taken from both binaries, has exactly one row:
  1. functions whose code differs, and those where only a reference differs (`fsdelta.py`);
  2. functions in one file only, 418's and 446's;
  3. initialised data that differs after moving (`datadiff.py`), and data that moved alone;
  4. every pin, exception and refusal of the second check (`pins.json`, `exceptions.json`);
  5. p31's own rows.

  A row outside the union fails too, unless its evidence is *read*. No pair may contradict `check_layout.py`.

**Acceptance Criteria:**
- Files the patch does not replace equal the reference; those it replaces equal the patch's: 11 binaries, 4 gauges, 10 adventures, 2 lessons.
- The checker passes. It fails when a row of any kind is missing (tried once each for *code*, *reference*, *data*, *added*, *removed*, *artefact*), and when a THROTTLE handler gets its old pair back.
- A removed function without callers, and a data row without an owner, fail unless the row says "none found".
- No row has an empty name or evidence, except those marked "not read". Those have an address.

## Implementation Notes

All by static reading; no 446 code has been run against ours.

- **Install.** `fs98pat1.exe` installs nothing under Wine 9.0; `INST.EXE /INF:fs98pat1 /NT`, run by hand in a private prefix, gives the
  same 5,452 files as `tools/extract_446.sh`, byte for byte. Details and checksums are in `docs/building.md`.
- **Table.** `tools/delta_446.tsv` has 537 rows: 123 code, 15 reference, 71 data, 242 added, 3 removed, 83 artefact.
  `tools/check_delta_446.py` derives the wanted rows from both binaries and p32's lists: 537 wanted, 0 errors. Of 8,633 systematic
  mutations of the table, none passes. **It does not check the wording of a row.**
- **Since 3.2a1** the checker uses the tools in the tree, `python3 -IB tools/check_delta_446.py ORIG446`: 540 rows, 0 errors; with the callback that the Story 3.4 trace added (446 `0x20700324`) 541 rows.
  The 537 are unchanged; 3 *artefact* rows came (G3D `0x206eac0c`, `0x206eaca6`, HOST `0x414c42`). 29 of the old artefacts were false reports of the
  prototypes that these tools no longer make. They stay, as an exact list (`HISTORICAL`), and their right address must still be what
  the map or the lined-up instructions give. Four rows of zero padding are reviewed exceptions (`PADDING`), checked against the bytes.
- **Texts of the 242 added rows**, all compared with the 446 code. For the 215 command handlers in CONTROLS a script took the table
  entry, name, engine or axis, step, limits and field from the bytes. No name, id, engine, axis, direction or on/off sense disagreed
  with the code. 20 handlers read whole confirmed the patterns. The other 27 rows (9 CONTROLS helpers, 18 in MULTIP, HOST, G3D, HG2D
  and MAIN) were read one by one. 161 texts changed: 8 were wrong or misleading, 153 incomplete or unclear.
- **Texts of the other 295 rows.** 71 code rows were reread in an earlier round (19 corrected). The other 224 now too: 70 code,
  reference and removed rows against the instructions of both versions, 154 data and artefact rows by a script that takes the
  statement or the cited addresses from the bytes. 29 changed: 15 were wrong, 14 incomplete. That includes two names and two owners.
  This also corrected 8 of the 71 and 2 of the 242: what MULTIP hands on is the aircraft's title, not its directory, and string
  0x9010 is `MP_CACHE`.
- **Fact check by Codex** of the 124 code, reference and added rows that rested on one reading (not the command handlers): 12 wrong rows,
  one wrong owner and 11 misleading omissions. All 24 were confirmed in the bytes and corrected. The same mistakes were then looked for
  elsewhere: 44 command texts now name the limits of `0x2067a8dc` or the low signed word, 11 more owner columns were incomplete, and
  `GEAR_SET` was wrong. No other condition was reversed, no other moved data row had users that changed, and 0x101d is the only packet
  whose length changed. In all, 80 rows changed.
- **`0x20852cf0` in MULTIP** is a *data* row, not an artefact as p31 had it: it is a G3D program that the patch changed.
- **Possible new retail bugs, by reading only**, in the module documents, not in `docs/retail-bugs.md`: the EGT limits,
  `ADF_LOWRANGE_SET`, three `_SET` commands with a value of 0x100 or more, `GEAR_SET` with a value
  other than 0 or 0x3fff, the endless loop in MULTIP `0x20868550`, and HG2D's
  restore of a saved 0. None of them exists at 418. They wait for Story 3.9.

## Verification

- `sha256sum` of both trees. No harness run and no build.
- Size: about 200 lines of script, and the documents. Reading and reconciling the rows is the larger part. No source change, so it can start now.
