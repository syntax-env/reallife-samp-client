# Door audio and weapon speech names (#1502, #1664)

**Done**: AEDoorAudioEntity.cpp's garage and entry-exit door events (159-163) as the DWARF's
`AUDIO_EVENT_GARAGE_DOOR_OPENING`/`_OPENED`/`_CLOSING`/`_CLOSED` and `AUDIO_EVENT_ENTRY_EXIT_DOOR_MOVING`, in the
switch labels, the playing-event checks and the `PlayDoorSound`/`AddAudioEvent` calls. Weapon.cpp's
`Say(182, ...)` as `CONTEXT_GLOBAL_SHOOT`.

**Learned**: the door entity's update chains OPENING into OPENED and CLOSING into CLOSED, which supports the names.

**Next**: `PlayDoorSound`'s first argument is a sound ID within the bank, which the DWARF doesn't name.
