# Widget condition and hydraulic flag names (#301)

Widget.cpp now names its three ConditionSatisfied arguments with the existing CWidgetHelpText CONDITION_FLAG_ANSWER_PHONE, CONDITION_FLAG_ATTACK and CONDITION_FLAG_GRAB constants. WidgetButtonEnterCar.cpp and WidgetButtonHydraulics.cpp name their hydraulic-installed tests with HF_HYDRAULICS_INSTALLED. This is five literal replacements; the initial claim overcounted the EnterCar tests by one.

Both originals' DWARF confirms values 128, 256, 8192 and 131072. No headers, declarations, types or nonmatching configuration change.

Windows NDK r15c verification of all three changed units: 73/73 emitted symbols match on armv7 (9,778 bytes) and arm64 (10,184 bytes). clang-format 21 and git diff --check pass. Full library integration is pending trusted PR CI; the normal PR follows the contributor's instruction to submit locally verified work ready for review while CI runs. Remaining widget literals are outside this pass.
