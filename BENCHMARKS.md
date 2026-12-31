# Evaluation

## Inline correction update

The local 0.2.0 run of `tests/evaluate.py` corrected 62 of 73 authored typos, preserved 38 of 39 clean entries and all 18 protected inputs. One clean term changed from `nodus` to `nodes`. The 95th percentile engine decision took 0.52 ms across 1,300 inputs. This measures the engine alone. The test cases include the motivating typo and its capitalized variant.

## Historical results for 0.1.0

The original engine was a bounded single-token correction system, not a general
contextual text editor. Timings are core CPU decision timings, not end-to-end
keystroke-to-display latency. They vary with scheduler load and hardware.

### Exact cache parity

On a cloud CPU, 12,700 repeated inputs from a 127-case authored diagnostic
cohort gave identical text, candidate counts and printed confidence with the
static candidate-score table and direct inference. Uncached p95 896 µs;
cached p95 449 µs (about 2× faster). Candidate-bearing p95 was 1,018 µs
uncached and 532 µs cached. Dictionary-only p95 was about 40 µs.

### Authored diagnostic cohort

70 typo inputs, 39 clean words (including unusual technical terms), and 18
protected inputs. The conservative neural/frequency agreement corrected 55/70
typos, changed zero of the remaining typos incorrectly, and preserved 38/39
clean words and all protected inputs. It mistakenly changed the unlisted term
`nodus`; the protected-word list can handle such project-specific terms.
The frequency-only baseline recovered 65/70 typos but changed two clean words.
This small cohort is an engineering diagnostic, not a blinded benchmark.

## External word-level diagnostics

The [TOEFL-Spell annotation file](https://github.com/EducationalTestingService/toefl-spell/tree/252ee893b75dbf6186facf9ffda5fc4bc5dc9eca)
(CC BY-SA 4.0) was filtered to unique lowercase ASCII nonword pairs (3–24
letters each, type M, excluding authored input tokens). We read the public
annotations only, not underlying essays, and do not redistribute them here.

| Policy | Correct changes | Incorrect changes | Unchanged | N |
|---|---:|---:|---:|---:|
| Conservative, cached | 1,486 | 96 | 1,916 | 3,498 |
| Weighted typo prior (experimental) | 1,591 | 125 | 1,782 | 3,498 |
| Dictionary frequency only | 2,210 | 408 | 880 | 3,498 |

The weighted variant increased recoveries but also incorrect changes. The
conservative policy remains the default. These counts are restricted
word-level diagnostics, not the paper's official metric.

A separate check on the public [makes-sense real typo evaluation](https://huggingface.co/datasets/makes-sense/keyboard-eval),
revision `bdf389722f90dd050af58f460a3778610b5e45b5`, `data/fix-real-seed1.jsonl`,
used 234 unique lowercase word pairs from the authors' 715 examples. The
conservative policy recovered 62 with 1 incorrect change; weighted 68 with 1;
frequency 99 with 12. This is an upstream regression diagnostic, not an
independent training-held-out result, and does not reproduce the authors'
contextual keystroke scoring.

## Sustained input

A deterministic sequence of 100,000 words contained 98,000 sampled known
spellings (from the valid-word lexicon) and 2,000 authored typo attempts.
All 98,000 known words were unchanged by construction; candidate-bearing p95
611 µs, p99 1,687 µs, maximum 25.4 ms on that CPU. Whole-process peak RSS
was about 21 MiB. No history of typed words is retained by the engine.

The fixed corpus, repeated decision parity and latency quantiles are
reproducible with the test scripts. Native Fcitx/Omarchy and end-to-end
application behavior must be verified separately.

## Omarchy 4.6.2 native guest

The exact source snapshot `e146e07b0582661da12bd02788387e74195c5c06` was transferred
to a disposable Omarchy guest with verified archive and model checksums. The
native Fcitx shared addon compiled and linked, and CTest's input-policy test
passed. The native standalone integrity suite reported 10 passing cases;
the parity test completed successfully. In the 100,000-word sustained test,
all 98,000 known words remained unchanged. On the 1,835 candidate-bearing
decisions, p50 was 415 µs, p95 581 µs, p99 747 µs, max 1,414 µs, and peak
RSS was 24,048 KiB. These remain engine decision measurements rather than
display latency.

A fresh native Qt Quick application on the actual Omarchy desktop displayed
both normal-input and sensitive-field checks as PASS: `teh,` and
`recieve` corrected; explicit literal entry and a domain stayed unchanged.
The companion bar plugin was enabled without an error. See the unmodified
native screenshot `preview.png`. This verifies the fixture, not every
application or toolkit.
