# Radio initialization station names

Part of #299, clean main 02378a57. Used existing NUM_RADIO_STATIONS for the initialization loop and RS_CLASSIC_HIP_HOP / RS_OFF for the unchanged initial random bounds. All three enum values (14, 1, 13) are confirmed in both original DWARFs. No header changes, probability changes or radio policy changes.

Windows NDK r15c: 19/19 functions match both ABIs (ARMv7 3,574 bytes; ARM64 3,940 bytes). All allocated sections are identical before/after: four ARMv7, six ARM64. Formatting and whitespace checks pass. Full-library CI is pending. Independent branch from the bank and collision naming PRs.
