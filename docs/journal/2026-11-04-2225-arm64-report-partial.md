# 2026-11-04: arm64's report counts non-matching code

**Done:** `tools/report.py` left arm64's `non_matching` at 0, so the site showed no partially matched code for that
version. A function its unit's arm64 object has but with other bytes now counts as `non_matching`, whatever its size;
functions the object doesn't have stay unmatched. On armv7, `non_matching` is still `config/nonmatching.csv`'s rows.

**Checked:** `make report-arm64`, with the build identical: 15,481 of 15,644 functions and 4,132,908 of 4,405,532
bytes matching, 272,624 non-matching, 2,821,504 linked. Every function not matching is one of ours that differs, so
`fuzzy_match_percent` is 100.
