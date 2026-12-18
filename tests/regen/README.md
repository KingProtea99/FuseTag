# Scenario regeneration

The rule scenarios check events that bots happen to cause, so they move whenever the bots or the base rules change. These scripts find
the events again and rewrite the scenario files (Python 3, after a Release build). Read the rewritten comments before committing.

- `regen_plain.py <first> <last>`: seed search for health, window and barrier rules on `scenes/tests/plain.scene`;
  `write_plain.py <seed>` writes them.
- `regen_oc.py [first] [last]`: seed search for cauldron and escape rules (rules v3); `write_oc.py` also writes `kick_rules` from academy seed 1 on `scenes/tests/one_cauldron.scene`; `write_oc.py <seed>` writes them.
- `regen_perks.py perks_a|perks_b <first>`: seed search where every perk and ability of that map triggers; `write()` in it writes the file.
- `v3_scenes.py`: one-off migration of the graybox and test scenes to rules v3 (removes herb sources and cabinets, adds two exit gates and two hatch spots); run once with `python3 -I tests/regen/v3_scenes.py`.
- `trace.py`: the shared helper (per-tick state values through `FuseTag_headless --test --update-expected`).

The cage scenarios (`attack_rules`, `swap_rules`, `rule_rows`) and `round_flow` are still rewritten by hand.
