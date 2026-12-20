# 2026-11-30: #2815 shared constants: the conversation topics, the fire count, the main script's size

**Done** (the follow-up round of #2815: constants several units share, defined once in the header that owns them):

- The conversation topics are the original's `AE_CONV_*` anonymous enum, which `tools/cuenums.py` listed "only in
  the original" for conversations.cpp (`Code/Audio/PC/GlobalSpeechContexts.h:6`). Our `GlobalSpeechContexts.h` now
  declares it, ahead of the moods' enum as in the original's file; conversations.cpp's two `switch (m_Topic)`s and
  its `m_Topic == 8`/`== 9` tests use it (conversations.o now has no enum only in the original), and so do the case
  labels of `CAEPedSpeechAudioEntity::WillPedChatAboutTopic` (case labels put no enum in the DWARF, so
  AEPedSpeechAudioEntity.o gains nothing). The `GetRandomNumberInRange(8, 10)` and `(0, 7)` ranges stay numbers.
- `MAX_FIRES` (Fire.h) in script3.cpp's and script12.cpp's three `ActualIndex < 60` checks on script fires.
- savegame_overlay.cpp's `MAIN_SCRIPT_SIZE` (270000) was script.h's `SIZE_MAIN_SCRIPT` under another name: it's
  gone and the six uses take script.h's.

**Left:** gamelogic.h's `NUM_WEAPON_SLOTS` (13) is Ped.h's `PED_NUM_WEAPON_SLOTS`, but gamelogic.h only
forward-declares `CPed` and about fifty units include it, so merging them would mean gamelogic.h including Ped.h.

**Checks:** `make` and `make ARCH=arm64` identical; `tools/cuenums.py --brief` over the changed objects and every
other unit that includes `GlobalSpeechContexts.h` shows no new "only in ours" (EventHandler.o's one predates this);
`tools/format.sh --check` clean.
