// LSPDNX host suite — the deterministic DLS batteries that ran in
// the boot self-test until 2026-11-08, ported verbatim (provenance:
// lspdnx-src-6be8ac43.zip, src/selftest.cpp lines 397-2388, minus the
// three lag-fix blocks at 1644-1758 which stayed in the boot path;
// Check2( -> HS_CHECK(, battery markers inserted at the section
// boundaries). StarkillerVv's call (2026-11-08): these checks are
// deterministic and belong on the PC side of the build, not in the
// game's startup path — they froze the game when the boot load ran
// in the world (bisects C/D/E). Edit THIS file to change the
// batteries; the harness compiles it against the tree's current
// src/dls.cpp + the pure functions extracted from src/dls_mem.cpp,
// so a parser/compose/forcer regression fails the build here
// instead of reaching the Switch.
// This file is included by main.cpp inside RunBatteries()'s scope.
                HS_BATTERY("embedded + parser fixtures");
                // Phase 2: DLS is the only lighting system. The embedded
                // police config carries the Stanier's real carcols
                // table (20 lights, siren setting 13) and the DLS
                // template's exact stage items; the DLS XML parser
                // handles a PC-style config (comma id lists, special
                // ids, a dormant TA mode, an Audio section); the
                // embedded default resolves for sheriff; and the garage
                // table is sane (9 of 11 stations carry a garage or a
                // spawn position; beaverRanger/prison carry neither).
                DlsCfg embPolice;
                const DlsFleetModel* policeFm = DlsFleetFor("police");
                if (policeFm) BuildEmbeddedDls(*policeFm, embPolice);
                HS_CHECK(embPolice.valid && embPolice.lightCount == 20);
                // Phase 4 (2026-11-07): the embedded default IS
                // the staged police.xml, parsed — Stage 1 carries
                // all 24 items (20 lights + 4 head/tail), its
                // first the alternating amber bar lamp with its
                // authored phase and colour.
                HS_CHECK(embPolice.hasDecl &&
                       embPolice.declCount == 3 &&
                       embPolice.stockStageNum == 3 &&
                       embPolice.stages[1].itemCount == 24 &&
                       embPolice.stages[1].items[0].id == 1 &&
                       embPolice.stages[1].items[0].seq == kDlsSeqAltA &&
                       embPolice.stages[1].items[0].phase == 314 &&
                       embPolice.stages[1].items[0].color == 0xFF4800);
                // The embedded Stage 3 is the declared stock
                // stage: the canonical stock mode (apply-default,
                // zero items — its authored sequences are
                // dormant). The defaults no longer author
                // pullover= at all (stripped 2026-11-13, after
                // the gate's removal): the field parses absent
                // (-1), inert as it was when authored.
                HS_CHECK(embPolice.stages[3].applyDefaultSiren &&
                       embPolice.stages[3].itemCount == 0 &&
                       embPolice.stages[3].pullover == -1);
                static const char kDlsTestXml[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Audio><AudioModes /></Audio>"
                    "<Modes>"
                    "<Mode name=\"Stage 1\"><Sequences>"
                    "<Item id=\"11,12\" "
                    "sequence=\"10101010101010101010101010101010\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 3\" "
                    "apply_default_siren_settings=\"true\"><Sequences>"
                    "<Item id=\"leftHeadLight\" "
                    "sequence=\"11001100110011001100110011001100\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"TA Left\"><Sequences>"
                    "<Item id=\"11\" "
                    "sequence=\"10001000100010001000100010001000\" />"
                    "</Sequences></Mode>"
                    "</Modes></Model></DLS>";
                DlsCfg parsedDls;
                const bool dlsParseOk =
                    ParseDlsText(kDlsTestXml, sizeof(kDlsTestXml) - 1,
                                 "police", parsedDls);
                HS_CHECK(dlsParseOk && parsedDls.stages[1].itemCount == 2);
                // Stage 3 is RESERVED = stock (§1 final model,
                // 2026-10-24): this fixture's Stage 3 mode carries
                // a leftHeadLight item, and NONE of it lands — the
                // slot is the canonical stock mode (apply-default,
                // zero items). Before this rule the check read
                // itemCount == 1 with items[0].kind == kDlsHeadL.
                HS_CHECK(parsedDls.stages[3].applyDefaultSiren &&
                       parsedDls.stages[3].itemCount == 0 &&
                       parsedDls.stages[3].present);
                // Dormant = TA Left + the ignored Stage 3 content
                // (counted so the drop stays visible; was 1 when
                // Stage 3 content still parsed).
                HS_CHECK(parsedDls.dormantModes == 2 && parsedDls.hasAudio);
                // Cycle derivation + handover placement: this sample's
                // Stages group walks Stage 2 FIRST, and its Stage 1 is
                // a sequences-free default-siren mode (the minimal
                // real-world config shape). Slots follow the parsed
                // stage NUMBER (stages[stage], LIVELIGHTS-STAGE-PREP
                // §1 — before this build the slots followed the
                // declared group's position); the declared group is
                // authoritative for which modes land, while the
                // walk order is the fixed 0-1-2-3 for every config
                // (his ruling, 2026-10-24), pinned separately below.
                static const char kDlsTestXml2[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Modes>"
                    "<Mode name=\"Stage 2\"><Sequences>"
                    "<Item id=\"7\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 1\" "
                    "apply_default_siren_settings=\"true\" />"
                    "</Modes>"
                    "<ControlGroups>"
                    "<ControlGroup name=\"Stages\" cycle=\"CYCLE_STAGES\">"
                    "<Modes><Mode>Stage 2</Mode><Mode>Stage 1</Mode>"
                    "</Modes></ControlGroup></ControlGroups>"
                    "</Model></DLS>";
                DlsCfg parsedDls2;
                const bool dlsParse2Ok =
                    ParseDlsText(kDlsTestXml2, sizeof(kDlsTestXml2) - 1,
                                 "police", parsedDls2);
                HS_CHECK(dlsParse2Ok && parsedDls2.stages[2].itemCount == 1 &&
                       parsedDls2.stages[2].items[0].id == 7);
                HS_CHECK(parsedDls2.stages[1].applyDefaultSiren &&
                       parsedDls2.stages[1].present &&
                       parsedDls2.stages[1].itemCount == 0);
                HS_CHECK(parsedDls2.dormantModes == 0);
                // Four-stage model + extension attributes
                // (LIVELIGHTS-STAGE-PREP §§1/2/4/5/8): this fixture
                // mirrors the FORMAT of his dls-stage0 set — a
                // Stage 0 mode and a 4-entry Stages group listing
                // Stage 0 first — with Stage 1 carrying the new
                // siren/bpm/tails attributes. (The dls-stage0 files
                // themselves are drafts; the FORMAT is the fixture,
                // not their final content.) siren= is parsed data
                // only this build — the Siren=Off runtime function
                // is held pending the Livelights v9 silent-burn
                // verdict; the verdict landing releases the build.
                static const char kDlsTestXml3[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Modes>"
                    "<Mode name=\"Stage 0\"><Sequences>"
                    "<Item id=\"5\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 1\" siren=\"off\" "
                    "bpm=\"3520\" tails=\"off\"><Sequences>"
                    "<Item id=\"6\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 2\"><Sequences>"
                    "<Item id=\"7\" "
                    "sequence=\"10101010101010101010101010101010\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 3\" "
                    "apply_default_siren_settings=\"true\" />"
                    "</Modes>"
                    "<ControlGroups>"
                    "<ControlGroup name=\"Stages\" cycle=\"CYCLE_STAGES\">"
                    "<Modes><Mode>Stage 0</Mode><Mode>Stage 1</Mode>"
                    "<Mode>Stage 2</Mode><Mode>Stage 3</Mode>"
                    "</Modes></ControlGroup></ControlGroups>"
                    "</Model></DLS>";
                DlsCfg parsedDls3;
                const bool dlsParse3Ok =
                    ParseDlsText(kDlsTestXml3, sizeof(kDlsTestXml3) - 1,
                                 "police", parsedDls3);
                HS_CHECK(dlsParse3Ok && parsedDls3.stages[0].present &&
                       parsedDls3.stages[1].present &&
                       parsedDls3.stages[2].present &&
                       parsedDls3.stages[3].present);
                HS_CHECK(parsedDls3.stages[1].siren == 1 &&
                       parsedDls3.stages[1].bpm == 3520 &&
                       parsedDls3.stages[1].tails == 1);
                HS_CHECK(parsedDls3.stages[2].siren == 0 &&
                       parsedDls3.stages[2].bpm == 0 &&
                       parsedDls3.stages[2].tails == 0);
                HS_CHECK(parsedDls3.stages[3].applyDefaultSiren);
                // Even an apply-default-only Stage 3 mode goes
                // through the ignore: its (empty) content counts
                // dormant, its registration comes from the group
                // entry below — slot canonical either way.
                HS_CHECK(parsedDls3.dormantModes == 1);
                HS_CHECK(parsedDls3.cycleLen == 4 &&
                       parsedDls3.cycleStage[0] == 0 &&
                       parsedDls3.cycleStage[1] == 1 &&
                       parsedDls3.cycleStage[2] == 2 &&
                       parsedDls3.cycleStage[3] == 3);
                // The cycle is the fixed 0-1-2-3 for every
                // config (his ruling, 2026-10-24 — all four
                // stages always staged, no Off in the cycle):
                // the forward walk wraps 3 -> 0 back to the
                // start, and the sentinel enters at 0 forward /
                // 3 back — the only from-outside entry left.
                HS_CHECK(DlsStageStep(&parsedDls3, kDlsStageOff, 1) == 0 &&
                       DlsStageStep(&parsedDls3, 0, 1) == 1 &&
                       DlsStageStep(&parsedDls3, 1, 1) == 2 &&
                       DlsStageStep(&parsedDls3, 2, 1) == 3 &&
                       DlsStageStep(&parsedDls3, 3, 1) == 0 &&
                       DlsStageStep(&parsedDls3, kDlsStageOff, -1) == 3);
                HS_CHECK(DlsStageStep(&parsedDls3, 0, -1) == 3 &&
                       DlsStageStep(&parsedDls3, 3, -1) == 2 &&
                       DlsStageStep(&parsedDls3, 2, -1) == 1 &&
                       DlsStageStep(&parsedDls3, 1, -1) == 0);
                // parsedDls2's group declares [Stage 2, Stage 1]
                // — that order governed the walk before this
                // build; now the cycle is the fixed {0,1,2,3}
                // and the walk is numeric like every config's.
                // (The group still decided which modes landed:
                // stages 1-2 above.)
                HS_CHECK(parsedDls2.cycleLen == 4 &&
                       parsedDls2.cycleStage[0] == 0 &&
                       parsedDls2.cycleStage[1] == 1 &&
                       parsedDls2.cycleStage[2] == 2 &&
                       parsedDls2.cycleStage[3] == 3 &&
                       DlsStageStep(&parsedDls2, kDlsStageOff, 1) == 0 &&
                       DlsStageStep(&parsedDls2, 2, 1) == 3 &&
                       DlsStageStep(&parsedDls2, 1, 1) == 2);
                // The full walk on a two-mode file, both
                // directions: every stage number is in the
                // cycle now — there is no outside stage left to
                // enter from.
                HS_CHECK(DlsStageStep(&parsedDls2, 0, 1) == 1 &&
                       DlsStageStep(&parsedDls2, 3, 1) == 0 &&
                       DlsStageStep(&parsedDls2, 0, -1) == 3 &&
                       DlsStageStep(&parsedDls2, 3, -1) == 2 &&
                       DlsStageStep(&parsedDls2, 2, -1) == 1 &&
                       DlsStageStep(&parsedDls2, 1, -1) == 0);
                HS_CHECK(parsedDls.cycleLen == 4 &&
                       parsedDls.cycleStage[0] == 0 &&
                       parsedDls.cycleStage[1] == 1 &&
                       parsedDls.cycleStage[2] == 2 &&
                       parsedDls.cycleStage[3] == 3);
                // Undefined = stock (generalized §1
                // canonicalization): parsedDls2 defines stages
                // 1-2 only, so its stage 0 slot is the canonical
                // stock mode, field for field equal to its
                // Stage 3 slot; fixture 1's undefined stage 2
                // reads the same.
                HS_CHECK(parsedDls2.stages[0].present &&
                       parsedDls2.stages[0].applyDefaultSiren &&
                       parsedDls2.stages[0].itemCount == 0 &&
                       parsedDls2.stages[0].bpm ==
                           parsedDls2.stages[3].bpm &&
                       parsedDls2.stages[0].tails ==
                           parsedDls2.stages[3].tails &&
                       parsedDls2.stages[0].siren ==
                           parsedDls2.stages[3].siren &&
                       parsedDls.stages[2].applyDefaultSiren &&
                       parsedDls.stages[2].itemCount == 0);
                // Stage 3 ignore rule, loaded fixture (§1 final
                // model): a Stage 3 mode carrying EVERYTHING —
                // siren/bpm/tails attributes, sequence items, a
                // head item, no apply-default flag — loses all of
                // it; stages 0-2 keep their counts; stage 3 still
                // cycles via its group entry; and the parsed slot
                // equals the embedded builder's slot field for
                // field (one stock representation, both producers).
                static const char kDlsTestXml4[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Modes>"
                    "<Mode name=\"Stage 0\"><Sequences>"
                    "<Item id=\"5\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 1\"><Sequences>"
                    "<Item id=\"6\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 2\"><Sequences>"
                    "<Item id=\"7\" "
                    "sequence=\"10101010101010101010101010101010\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 3\" siren=\"off\" "
                    "bpm=\"9999\" tails=\"off\"><Sequences>"
                    "<Item id=\"9\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "<Item id=\"leftHeadLight\" "
                    "sequence=\"11001100110011001100110011001100\" />"
                    "</Sequences></Mode>"
                    "</Modes>"
                    "<ControlGroups>"
                    "<ControlGroup name=\"Stages\" cycle=\"CYCLE_STAGES\">"
                    "<Modes><Mode>Stage 0</Mode><Mode>Stage 1</Mode>"
                    "<Mode>Stage 2</Mode><Mode>Stage 3</Mode>"
                    "</Modes></ControlGroup></ControlGroups>"
                    "</Model></DLS>";
                DlsCfg parsedDls4;
                const bool dlsParse4Ok =
                    ParseDlsText(kDlsTestXml4, sizeof(kDlsTestXml4) - 1,
                                 "police", parsedDls4);
                HS_CHECK(dlsParse4Ok && parsedDls4.stages[0].itemCount == 1 &&
                       parsedDls4.stages[1].itemCount == 1 &&
                       parsedDls4.stages[2].itemCount == 1);
                HS_CHECK(parsedDls4.stages[3].present &&
                       parsedDls4.stages[3].applyDefaultSiren &&
                       parsedDls4.stages[3].itemCount == 0 &&
                       parsedDls4.stages[3].bpm == 0 &&
                       parsedDls4.stages[3].tails == 0 &&
                       parsedDls4.stages[3].siren == 0);
                HS_CHECK(parsedDls4.cycleLen == 4 &&
                       parsedDls4.cycleStage[3] == 3 &&
                       DlsStageStep(&parsedDls4, 2, 1) == 3);
                HS_CHECK(parsedDls4.dormantModes == 1);
                HS_CHECK(parsedDls4.stages[3].present ==
                           embPolice.stages[3].present &&
                       parsedDls4.stages[3].applyDefaultSiren ==
                           embPolice.stages[3].applyDefaultSiren &&
                       parsedDls4.stages[3].itemCount ==
                           embPolice.stages[3].itemCount &&
                       parsedDls4.stages[3].bpm ==
                           embPolice.stages[3].bpm &&
                       parsedDls4.stages[3].tails ==
                           embPolice.stages[3].tails &&
                       parsedDls4.stages[3].siren ==
                           embPolice.stages[3].siren);
                // A config defining ONLY Stage 1 (no Stages
                // group): the fixed cycle still walks all four
                // stages, and the undefined stages 0/2 stand as
                // stock beside the reserved Stage 3 — the parser
                // synthesizes no copies of Stage 1.
                static const char kDlsTestXml5[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Modes>"
                    "<Mode name=\"Stage 1\"><Sequences>"
                    "<Item id=\"6\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "</Modes></Model></DLS>";
                DlsCfg parsedDls5;
                const bool dlsParse5Ok =
                    ParseDlsText(kDlsTestXml5, sizeof(kDlsTestXml5) - 1,
                                 "police", parsedDls5);
                HS_CHECK(dlsParse5Ok && parsedDls5.stages[1].present &&
                       parsedDls5.stages[1].itemCount == 1);
                HS_CHECK(parsedDls5.stages[0].present &&
                       parsedDls5.stages[0].applyDefaultSiren &&
                       parsedDls5.stages[0].itemCount == 0 &&
                       parsedDls5.stages[2].present &&
                       parsedDls5.stages[2].applyDefaultSiren &&
                       parsedDls5.stages[2].itemCount == 0 &&
                       parsedDls5.stages[3].applyDefaultSiren);
                HS_CHECK(DlsStageStep(&parsedDls5, 0, 1) == 1 &&
                       DlsStageStep(&parsedDls5, 1, 1) == 2 &&
                       DlsStageStep(&parsedDls5, 2, 1) == 3 &&
                       DlsStageStep(&parsedDls5, 3, 1) == 0 &&
                       DlsStageStep(&parsedDls5, kDlsStageOff, 1) == 0 &&
                       DlsStageStep(&parsedDls5, kDlsStageOff, -1) == 3);
                HS_BATTERY("final configs (Livelights v22 finals)");
                // The Livelights v22 contract (2026-10-25): his
                // FINAL Stanier/sheriff configs — the files in
                // docs/final-configs/, exported by Livelights v22
                // and declared final — embedded verbatim below as
                // the fixture corpus. They exercise steadyon /
                // steady / steadyf and siren="off" on Stages 0-1
                // and seven authored phases (one in Stage 0, six
                // in Stage 1); brightness / boost ride the
                // synthetic fixtures further down (the finals
                // carry neither — the contract accepts both). A
                // legacy file (fixture 5, above) carries none of
                // the new fields: every one reads unset.
                HS_CHECK(parsedDls5.stages[1].steadySet == 0 &&
                       !parsedDls5.stages[1].steadyOn &&
                       !parsedDls5.stages[1].steadyNamed &&
                       parsedDls5.stages[1].steadyF18 == 2.0f &&
                       parsedDls5.stages[1].brightness == -1 &&
                       !parsedDls5.stages[1].boost &&
                       parsedDls5.stages[1].items[0].phase == -1 &&
                       embPolice.stages[0].steadySet == 0 &&
                       embPolice.stages[0].brightness == -1 &&
                       !embPolice.stages[0].boost);
                static const char kDlsFinalXml[] =
                    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                    "<!-- DLSv2 VEHICLE CONFIGURATION FILE - exported by livelights (Switch siren editor) from siren setting 13 \"police dual lightbar\"; the working copy's three config stage slots (Stage 0-2) are emitted as edited (identical unless a config was loaded and its stages diverged); Stage 3 is the vehicle's stock setting and is never emitted as a mode; each stage's own Steadylights set is emitted all-ones in that stage only; non-Auto head/tail channels are emitted as per-stage sequence items; a stage with Siren Off carries siren=\"off\" and a stage with an authored BPM carries bpm=\"N\" on its mode tag; a light with an authored phase carries phase=\"...\" on its Item; a stage's steady master and set carry steadyon=/steady=, its steady recipe float steadyf=, its brightness brightness=\"N\" (hundredths) and its BPM boost boost=\"3520\" on the same tag -->\n"
                    "<Model vehicles=\"police\">\n"
                    "\t<Modes>\n"
                    "\t\t<Mode name=\"Stage 0\" siren=\"off\" steadyon=\"1\" steady=\"1,2,5,9,10,11,14\" steadyf=\"2\">\n"
                    "\t\t\t<Sequences>\n"
                    "\t\t\t\t<Item id=\"1\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"2\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"3\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"4\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"5\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"6\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"7\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"8\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"9\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"10\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"11\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"12\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"13\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"14\" sequence=\"11111111111111111111111111111111\" phase=\"3.11\"/>\n"
                    "\t\t\t\t<Item id=\"15\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"16\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"17\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"18\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"19\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"20\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"leftHeadLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"rightHeadLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"leftTailLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"rightTailLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t</Sequences>\n"
                    "\t\t</Mode>\n"
                    "\t\t<Mode name=\"Stage 1\" siren=\"off\" steadyon=\"1\" steady=\"1,9,10,11\" steadyf=\"2\">\n"
                    "\t\t\t<Sequences>\n"
                    "\t\t\t\t<Item id=\"1\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"2\" sequence=\"01010101010101010101010101010101\" phase=\"3.21\"/>\n"
                    "\t\t\t\t<Item id=\"3\" sequence=\"10101010101010101010101010101010\" phase=\"3.22\"/>\n"
                    "\t\t\t\t<Item id=\"4\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"5\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"6\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"7\" sequence=\"01010101010101010101010101010101\" phase=\"0.26\"/>\n"
                    "\t\t\t\t<Item id=\"8\" sequence=\"10101010101010101010101010101010\" phase=\"5.98\"/>\n"
                    "\t\t\t\t<Item id=\"9\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"10\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"11\" sequence=\"11111111111111111111111111111111\" phase=\"3.14\"/>\n"
                    "\t\t\t\t<Item id=\"12\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"13\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"14\" sequence=\"11111111111111111111111111111111\" phase=\"3.14\"/>\n"
                    "\t\t\t\t<Item id=\"15\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"16\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"17\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"18\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"19\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"20\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"leftHeadLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"rightHeadLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"leftTailLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"rightTailLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t</Sequences>\n"
                    "\t\t</Mode>\n"
                    "\t\t<Mode name=\"Stage 2\">\n"
                    "\t\t\t<Sequences>\n"
                    "\t\t\t\t<Item id=\"1\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"2\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"3\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"4\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"5\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"6\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"7\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"8\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"9\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"10\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"11\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"12\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"13\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"14\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"15\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"16\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"17\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"18\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"19\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"20\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t</Sequences>\n"
                    "\t\t</Mode>\n"
                    "\t</Modes>\n"
                    "\t<ControlGroups>\n"
                    "\t\t<ControlGroup name=\"Stages\" cycle=\"CYCLE_STAGES\" rev_cycle=\"REVERSE_CYCLE_STAGES\" toggle=\"TOGGLE_STAGES\">\n"
                    "\t\t\t<Modes>\n"
                    "\t\t\t\t<Mode>Stage 0</Mode>\n"
                    "\t\t\t\t<Mode>Stage 1</Mode>\n"
                    "\t\t\t\t<Mode>Stage 2</Mode>\n"
                    "\t\t\t\t<Mode>Stage 3</Mode>\n"
                    "\t\t\t</Modes>\n"
                    "\t\t</ControlGroup>\n"
                    "\t</ControlGroups>\n"
                    "</Model>\n"
                    "";
                static const char kDlsFinalXmlSheriff[] =
                    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                    "<!-- DLSv2 VEHICLE CONFIGURATION FILE - exported by livelights (Switch siren editor) from siren setting 13 \"police dual lightbar\"; the working copy's three config stage slots (Stage 0-2) are emitted as edited (identical unless a config was loaded and its stages diverged); Stage 3 is the vehicle's stock setting and is never emitted as a mode; each stage's own Steadylights set is emitted all-ones in that stage only; non-Auto head/tail channels are emitted as per-stage sequence items; a stage with Siren Off carries siren=\"off\" and a stage with an authored BPM carries bpm=\"N\" on its mode tag; a light with an authored phase carries phase=\"...\" on its Item; a stage's steady master and set carry steadyon=/steady=, its steady recipe float steadyf=, its brightness brightness=\"N\" (hundredths) and its BPM boost boost=\"3520\" on the same tag -->\n"
                    "<Model vehicles=\"sheriff\">\n"
                    "\t<Modes>\n"
                    "\t\t<Mode name=\"Stage 0\" siren=\"off\" steadyon=\"1\" steady=\"1,2,5,9,10,11,14\" steadyf=\"2\">\n"
                    "\t\t\t<Sequences>\n"
                    "\t\t\t\t<Item id=\"1\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"2\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"3\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"4\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"5\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"6\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"7\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"8\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"9\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"10\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"11\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"12\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"13\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"14\" sequence=\"11111111111111111111111111111111\" phase=\"3.11\"/>\n"
                    "\t\t\t\t<Item id=\"15\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"16\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"17\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"18\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"19\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"20\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"leftHeadLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"rightHeadLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"leftTailLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"rightTailLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t</Sequences>\n"
                    "\t\t</Mode>\n"
                    "\t\t<Mode name=\"Stage 1\" siren=\"off\" steadyon=\"1\" steady=\"1,9,10,11\" steadyf=\"2\">\n"
                    "\t\t\t<Sequences>\n"
                    "\t\t\t\t<Item id=\"1\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"2\" sequence=\"01010101010101010101010101010101\" phase=\"3.21\"/>\n"
                    "\t\t\t\t<Item id=\"3\" sequence=\"10101010101010101010101010101010\" phase=\"3.22\"/>\n"
                    "\t\t\t\t<Item id=\"4\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"5\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"6\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"7\" sequence=\"01010101010101010101010101010101\" phase=\"0.26\"/>\n"
                    "\t\t\t\t<Item id=\"8\" sequence=\"10101010101010101010101010101010\" phase=\"5.98\"/>\n"
                    "\t\t\t\t<Item id=\"9\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"10\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"11\" sequence=\"11111111111111111111111111111111\" phase=\"3.14\"/>\n"
                    "\t\t\t\t<Item id=\"12\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"13\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"14\" sequence=\"11111111111111111111111111111111\" phase=\"3.14\"/>\n"
                    "\t\t\t\t<Item id=\"15\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"16\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"17\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"18\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"19\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"20\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"leftHeadLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"rightHeadLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"leftTailLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t\t<Item id=\"rightTailLight\" sequence=\"00000000000000000000000000000000\"/>\n"
                    "\t\t\t</Sequences>\n"
                    "\t\t</Mode>\n"
                    "\t\t<Mode name=\"Stage 2\">\n"
                    "\t\t\t<Sequences>\n"
                    "\t\t\t\t<Item id=\"1\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"2\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"3\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"4\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"5\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"6\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"7\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"8\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"9\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"10\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"11\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"12\" sequence=\"01010101010101010101010101010101\"/>\n"
                    "\t\t\t\t<Item id=\"13\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"14\" sequence=\"10101010101010101010101010101010\"/>\n"
                    "\t\t\t\t<Item id=\"15\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"16\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"17\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"18\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"19\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t\t<Item id=\"20\" sequence=\"11111111111111111111111111111111\"/>\n"
                    "\t\t\t</Sequences>\n"
                    "\t\t</Mode>\n"
                    "\t</Modes>\n"
                    "\t<ControlGroups>\n"
                    "\t\t<ControlGroup name=\"Stages\" cycle=\"CYCLE_STAGES\" rev_cycle=\"REVERSE_CYCLE_STAGES\" toggle=\"TOGGLE_STAGES\">\n"
                    "\t\t\t<Modes>\n"
                    "\t\t\t\t<Mode>Stage 0</Mode>\n"
                    "\t\t\t\t<Mode>Stage 1</Mode>\n"
                    "\t\t\t\t<Mode>Stage 2</Mode>\n"
                    "\t\t\t\t<Mode>Stage 3</Mode>\n"
                    "\t\t\t</Modes>\n"
                    "\t\t</ControlGroup>\n"
                    "\t</ControlGroups>\n"
                    "</Model>\n"
                    "";
                DlsCfg finPolice;
                const bool finPoliceOk =
                    ParseDlsText(kDlsFinalXml, sizeof(kDlsFinalXml) - 1,
                                 "police", finPolice);
                const uint32_t kFinSet0 =
                    (1u << 0) | (1u << 1) | (1u << 4) | (1u << 8) |
                    (1u << 9) | (1u << 10) | (1u << 13);
                const uint32_t kFinSet1 =
                    (1u << 0) | (1u << 8) | (1u << 9) | (1u << 10);
                HS_CHECK(finPoliceOk && finPolice.stages[0].present &&
                       finPolice.stages[0].siren == 1 &&
                       finPolice.stages[0].steadyOn &&
                       finPolice.stages[0].steadySet == kFinSet0 &&
                       finPolice.stages[0].steadyF18 == 2.0f &&
                       finPolice.stages[0].brightness == -1 &&
                       !finPolice.stages[0].boost &&
                       finPolice.stages[0].itemCount == 24);
                HS_CHECK(finPolice.stages[1].present &&
                       finPolice.stages[1].siren == 1 &&
                       finPolice.stages[1].steadyOn &&
                       finPolice.stages[1].steadySet == kFinSet1 &&
                       finPolice.stages[1].steadyF18 == 2.0f &&
                       finPolice.stages[1].itemCount == 24 &&
                       finPolice.stages[2].present &&
                       finPolice.stages[2].itemCount == 20 &&
                       finPolice.stages[2].siren == 0 &&
                       finPolice.stages[2].steadySet == 0 &&
                       !finPolice.stages[2].steadyOn &&
                       finPolice.stages[2].brightness == -1 &&
                       !finPolice.stages[2].boost &&
                       finPolice.stages[3].applyDefaultSiren &&
                       finPolice.stages[3].steadySet == 0 &&
                       finPolice.stages[3].brightness == -1);
                // All seven authored phases, field for field:
                // Stage 0 light 14 = 3.11; Stage 1 lights
                // 2/3/7/8/11/14 = 3.21/3.22/0.26/5.98/3.14/3.14.
                const bool finPhasesOk =
                    DlsTestItemPhase(finPolice.stages[0], 14) == 311 &&
                    DlsTestPhaseCount(finPolice.stages[0]) == 1 &&
                    DlsTestItemPhase(finPolice.stages[1], 2) == 321 &&
                    DlsTestItemPhase(finPolice.stages[1], 3) == 322 &&
                    DlsTestItemPhase(finPolice.stages[1], 7) == 26 &&
                    DlsTestItemPhase(finPolice.stages[1], 8) == 598 &&
                    DlsTestItemPhase(finPolice.stages[1], 11) == 314 &&
                    DlsTestItemPhase(finPolice.stages[1], 14) == 314 &&
                    DlsTestPhaseCount(finPolice.stages[1]) == 6 &&
                    DlsTestPhaseCount(finPolice.stages[2]) == 0;
                HS_CHECK(finPhasesOk);
                // The sheriff final is the same content under its
                // own model line: it binds to sheriff and parses
                // to the same stages, field for field.
                DlsCfg finSheriff;
                const bool finSheriffOk =
                    ParseDlsText(kDlsFinalXmlSheriff,
                                 sizeof(kDlsFinalXmlSheriff) - 1,
                                 "sheriff", finSheriff);
                bool finSame = finSheriffOk;
                for (int32_t s = 0; s < 3 && finSame; ++s) {
                    const DlsMode& a = finPolice.stages[s];
                    const DlsMode& b = finSheriff.stages[s];
                    if (a.itemCount != b.itemCount ||
                        a.siren != b.siren ||
                        a.steadySet != b.steadySet ||
                        a.steadyOn != b.steadyOn ||
                        a.steadyF18 != b.steadyF18 ||
                        a.brightness != b.brightness ||
                        a.boost != b.boost ||
                        a.pin != b.pin || a.pinClock != b.pinClock)
                        finSame = false;
                    for (int32_t i = 0; i < a.itemCount && finSame;
                         ++i)
                        if (a.items[i].kind != b.items[i].kind ||
                            a.items[i].id != b.items[i].id ||
                            a.items[i].seq != b.items[i].seq ||
                            a.items[i].phase != b.items[i].phase)
                            finSame = false;
                }
                HS_CHECK(finSame);
                const bool finParseOk = finPoliceOk && finPhasesOk &&
                                        finSame;
                const int32_t finPhaseTotal =
                    DlsTestPhaseCount(finPolice.stages[0]) +
                    DlsTestPhaseCount(finPolice.stages[1]);
                int32_t finSteadyTotal = 0;
                for (int32_t i = 0; i < kDlsMaxLights; ++i)
                    if (finPolice.stages[0].steadySet &
                        (1u << uint32_t(i)))
                        ++finSteadyTotal;
                HS_BATTERY("legacy compose");
                // Compose against a stock table image: every word
                // a stage writes, asserted exactly — the authored
                // value where the stage carries one, the stock
                // word out of the image everywhere else.
                uint32_t snapImg[kDmSettingBlockSize / 4];
                for (uint64_t w = 0; w < kDmSettingBlockSize / 4; ++w)
                    snapImg[w] = 0xA5000000u + uint32_t(w);
                snapImg[0x2C / 4] = 220;  // setting 13's stock BPM
                snapImg[(0x48u + 2u * 0x48u) / 4u + kDmColorOff / 4] =
                    0xFF804020u;  // light 3's stock colour (fixture 6)
                // Stage 0: all-ones on ids {1,2,5,6,9,10,11,14}
                // (light 6 is all-ones but NOT a steady member —
                // its +0x18 keeps the stock word: the recipe
                // lands on set members only), the phase on light
                // 14, the recipe float on the seven members, stock
                // words everywhere else, stock rate (no bpm /
                // boost in the finals).
                bool finCompose0 = true;
                for (int32_t l = 0; l < kSigLights; ++l) {
                    uint32_t f = 0, p = 0, h = 0, c = 0;
                    DlsComposeLightWords(finPolice.stages[0], l,
                                         snapImg, f, p, h, c);
                    const uint32_t base =
                        (0x48u + uint32_t(l) * 0x48u) / 4u;
                    const bool allOn =
                        l == 0 || l == 1 || l == 4 || l == 5 ||
                        l == 8 || l == 9 || l == 10 || l == 13;
                    if (f != (allOn ? 0xFFFFFFFFu : 0u))
                        finCompose0 = false;
                    const uint32_t wantP =
                        l == 13 ? DlsPhaseWordForHundredths(311)
                                : snapImg[base + kDmPhaseOff / 4];
                    if (p != wantP) finCompose0 = false;
                    const bool member =
                        (kFinSet0 & (1u << uint32_t(l))) != 0;
                    const uint32_t wantH =
                        member ? FloatBits(2.0f)
                               : snapImg[base + kDmF18Off / 4];
                    if (h != wantH) finCompose0 = false;
                    if (c != snapImg[base + kDmColorOff / 4])
                        finCompose0 = false;
                }
                HS_CHECK(finCompose0 &&
                       DlsStageRateWord(finPolice.stages[0],
                                        snapImg[0x2C / 4]) == 220 &&
                       FloatBits(2.0f) == 0x40000000u);
                // Stage 1: the wig-wag flashes bit-reversed, six
                // phases, the recipe float on members {1,9,10,11}.
                static const uint32_t kFinFlash1[20] = {
                    0xFFFFFFFFu, 0x55555555u, 0xAAAAAAAAu, 0xAAAAAAAAu,
                    0x55555555u, 0xFFFFFFFFu, 0x55555555u, 0xAAAAAAAAu,
                    0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0x55555555u,
                    0x55555555u, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu,
                    0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
                bool finCompose1 = true;
                for (int32_t l = 0; l < kSigLights; ++l) {
                    uint32_t f = 0, p = 0, h = 0, c = 0;
                    DlsComposeLightWords(finPolice.stages[1], l,
                                         snapImg, f, p, h, c);
                    const uint32_t base =
                        (0x48u + uint32_t(l) * 0x48u) / 4u;
                    if (f != kFinFlash1[l]) finCompose1 = false;
                    const int32_t ph =
                        l == 1    ? 321
                        : l == 2  ? 322
                        : l == 6  ? 26
                        : l == 7  ? 598
                        : l == 10 ? 314
                        : l == 13 ? 314
                                  : -1;
                    const uint32_t wantP =
                        ph >= 0 ? DlsPhaseWordForHundredths(ph)
                                : snapImg[base + kDmPhaseOff / 4];
                    if (p != wantP) finCompose1 = false;
                    const bool member =
                        (kFinSet1 & (1u << uint32_t(l))) != 0;
                    const uint32_t wantH =
                        member ? FloatBits(2.0f)
                               : snapImg[base + kDmF18Off / 4];
                    if (h != wantH) finCompose1 = false;
                    if (c != snapImg[base + kDmColorOff / 4])
                        finCompose1 = false;
                }
                HS_CHECK(finCompose1 &&
                       DlsStageRateWord(finPolice.stages[1],
                                        snapImg[0x2C / 4]) == 220);
                // Zero residue across stage switches: a stage
                // composed over another stage's image equals the
                // same stage composed over the stock image, word
                // for word (the full restore on release is the
                // snapshot writeback, DlsMemWriteSnapshotBack).
                uint32_t imgA[kDmSettingBlockSize / 4];
                uint32_t imgB[kDmSettingBlockSize / 4];
                bool finResidue = true;
                for (uint64_t w = 0; w < kDmSettingBlockSize / 4; ++w)
                    imgA[w] = imgB[w] = snapImg[w];
                DlsComposeStageImage(finPolice.stages[0], snapImg,
                                     imgA);
                DlsComposeStageImage(finPolice.stages[2], snapImg,
                                     imgA);
                DlsComposeStageImage(finPolice.stages[2], snapImg,
                                     imgB);
                for (uint64_t w = 0; w < kDmSettingBlockSize / 4; ++w)
                    if (imgA[w] != imgB[w]) finResidue = false;
                for (uint64_t w = 0; w < kDmSettingBlockSize / 4; ++w)
                    imgA[w] = imgB[w] = snapImg[w];
                DlsComposeStageImage(finPolice.stages[0], snapImg,
                                     imgA);
                DlsComposeStageImage(finPolice.stages[1], snapImg,
                                     imgA);
                DlsComposeStageImage(finPolice.stages[1], snapImg,
                                     imgB);
                for (uint64_t w = 0; w < kDmSettingBlockSize / 4; ++w)
                    if (imgA[w] != imgB[w]) finResidue = false;
                HS_CHECK(finResidue);
                // Fixture 6: brightness + boost (the finals carry
                // neither; any v22 file renders whole). The
                // steady set implies its master with no steadyon=.
                static const char kDlsTestXml6[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Modes>"
                    "<Mode name=\"Stage 1\" bpm=\"1800\" "
                    "brightness=\"150\" boost=\"3520\" "
                    "steady=\"3\"><Sequences>"
                    "<Item id=\"3\" phase=\"1.57\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "</Modes></Model></DLS>";
                DlsCfg parsedDls6;
                const bool dlsParse6Ok =
                    ParseDlsText(kDlsTestXml6, sizeof(kDlsTestXml6) - 1,
                                 "police", parsedDls6);
                HS_CHECK(dlsParse6Ok && parsedDls6.stages[1].boost &&
                       parsedDls6.stages[1].brightness == 150 &&
                       parsedDls6.stages[1].bpm == 1800 &&
                       parsedDls6.stages[1].steadyOn &&
                       parsedDls6.stages[1].steadySet == (1u << 2) &&
                       DlsTestItemPhase(parsedDls6.stages[1], 3) == 157);
                // Compose: boost wins over bpm= for the rate word;
                // brightness scales the SNAPSHOT colour (light 3's
                // stock 0xFF804020 at x1.50 = 0xFFC06030 — the
                // editor's (v*h + 50) / 100 per channel, alpha
                // kept); the member's +0x18 takes the default
                // recipe float; the phase word is the authored one.
                uint32_t f6 = 0, p6 = 0, h6 = 0, c6 = 0;
                DlsComposeLightWords(parsedDls6.stages[1], 2, snapImg,
                                     f6, p6, h6, c6);
                HS_CHECK(DlsStageRateWord(parsedDls6.stages[1],
                                        snapImg[0x2C / 4]) == 3520 &&
                       c6 == 0xFFC06030u &&
                       DlsScaleColorWord(0xFF804020u, 150) ==
                           0xFFC06030u &&
                       DlsScaleColorWord(0xFF804020u, 100) ==
                           0xFF804020u &&
                       h6 == FloatBits(2.0f) &&
                       p6 == DlsPhaseWordForHundredths(157) &&
                       f6 == 0xFFFFFFFFu);
                // Rate precedence, isolated: bpm= alone wins over
                // stock; boost + bpm= writes the boost (fixture 6,
                // asserted in its compose above as well).
                HS_CHECK(DlsStageRateWord(parsedDls3.stages[1], 220) ==
                           3520 &&
                       DlsStageRateWord(parsedDls3.stages[2], 220) ==
                           220 &&
                       DlsStageRateWord(parsedDls6.stages[1], 220) ==
                           3520);
                // Fixture 7: malformed values read as absent,
                // never a crash and never a partial value: phases
                // past 6.28 and at finer precision, a non-numeric
                // steadyf, an out-of-range brightness, a boost
                // that is not "3520", out-of-range steady ids —
                // while the boundary phase 6.28 and the legacy
                // 3.1416 spelling land, an explicit steadyon="0"
                // holds the master off over a non-empty set, and
                // an attributes-only mode still counts present
                // (the editor's rule).
                static const char kDlsTestXml7[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Modes>"
                    "<Mode name=\"Stage 1\" steadyf=\"abc\" "
                    "brightness=\"1001\" boost=\"3000\" "
                    "steady=\"0,21,3\" steadyon=\"0\"><Sequences>"
                    "<Item id=\"1\" phase=\"7.5\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "<Item id=\"2\" phase=\"1.234\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "<Item id=\"3\" phase=\"6.28\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "<Item id=\"4\" phase=\"6.29\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "<Item id=\"5\" phase=\"3.1416\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 2\" steadyon=\"1\" "
                    "brightness=\"120\" />"
                    "</Modes></Model></DLS>";
                DlsCfg parsedDls7;
                const bool dlsParse7Ok =
                    ParseDlsText(kDlsTestXml7, sizeof(kDlsTestXml7) - 1,
                                 "police", parsedDls7);
                HS_CHECK(dlsParse7Ok &&
                       DlsTestItemPhase(parsedDls7.stages[1], 1) ==
                           -1 &&
                       DlsTestItemPhase(parsedDls7.stages[1], 2) ==
                           -1 &&
                       DlsTestItemPhase(parsedDls7.stages[1], 3) ==
                           628 &&
                       DlsTestItemPhase(parsedDls7.stages[1], 4) ==
                           -1 &&
                       DlsTestItemPhase(parsedDls7.stages[1], 5) ==
                           314 &&
                       parsedDls7.stages[1].steadyF18 == 2.0f &&
                       parsedDls7.stages[1].brightness == -1 &&
                       !parsedDls7.stages[1].boost &&
                       parsedDls7.stages[1].steadySet == (1u << 2) &&
                       !parsedDls7.stages[1].steadyOn &&
                       parsedDls7.stages[2].present &&
                       parsedDls7.stages[2].itemCount == 0 &&
                       parsedDls7.stages[2].brightness == 120 &&
                       parsedDls7.stages[2].steadyOn);
                // v23 fixture 8: pin= / pintimes= parse — the
                // exact spellings land, absence reads Off /
                // Clock, malformed reads absent, and a mode
                // carrying ONLY pin attributes counts present
                // (the present rule covers pinNamed).
                static const char kDlsTestXml8[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Modes>"
                    "<Mode name=\"Stage 0\" pin=\"on\" "
                    "pintimes=\"fresh\"><Sequences>"
                    "<Item id=\"1\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 1\" pin=\"off\" "
                    "pintimes=\"clock\" />"
                    "<Mode name=\"Stage 2\" pin=\"banana\" "
                    "pintimes=\"later\"><Sequences>"
                    "<Item id=\"1\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "</Modes></Model></DLS>";
                DlsCfg parsedDls8;
                const bool dlsParse8Ok =
                    ParseDlsText(kDlsTestXml8, sizeof(kDlsTestXml8) - 1,
                                 "police", parsedDls8);
                HS_CHECK(dlsParse8Ok && parsedDls8.stages[0].pin &&
                       !parsedDls8.stages[0].pinClock &&
                       parsedDls8.stages[0].pinNamed);
                HS_CHECK(parsedDls8.stages[1].present &&
                       parsedDls8.stages[1].itemCount == 0 &&
                       !parsedDls8.stages[1].pin &&
                       parsedDls8.stages[1].pinClock &&
                       parsedDls8.stages[1].pinNamed);
                HS_CHECK(!parsedDls8.stages[2].pin &&
                       parsedDls8.stages[2].pinClock &&
                       !parsedDls8.stages[2].pinNamed);
                // Legacy files (no pin attributes anywhere —
                // the v22 fixtures and the finals) read pin
                // Off / Clock on every stage.
                HS_CHECK(!parsedDls6.stages[1].pin &&
                       parsedDls6.stages[1].pinClock &&
                       !finPolice.stages[0].pin &&
                       !finPolice.stages[1].pin &&
                       !finPolice.stages[2].pin &&
                       finPolice.stages[0].pinClock &&
                       finPolice.stages[1].pinClock &&
                       finPolice.stages[2].pinClock);
                // v23: the finals' head/tail items APPLY —
                // Stages 0/1 carry all four channels at
                // all-zero (Off), so all four header words
                // compose 0; Stage 2 carries none, so all four
                // compose the snapshot words (Auto).
                {
                    uint32_t ht[4];
                    DlsComposeHeadTailWords(finPolice.stages[0],
                                            snapImg, ht);
                    HS_CHECK(ht[0] == 0 && ht[1] == 0 && ht[2] == 0 &&
                           ht[3] == 0);
                    DlsComposeHeadTailWords(finPolice.stages[1],
                                            snapImg, ht);
                    HS_CHECK(ht[0] == 0 && ht[1] == 0 && ht[2] == 0 &&
                           ht[3] == 0);
                    DlsComposeHeadTailWords(finPolice.stages[2],
                                            snapImg, ht);
                    HS_CHECK(ht[0] == snapImg[0x30 / 4] &&
                           ht[1] == snapImg[0x34 / 4] &&
                           ht[2] == snapImg[0x38 / 4] &&
                           ht[3] == snapImg[0x3C / 4]);
                }
                // v23 fixture 9: head/tail compose semantics —
                // a Pattern item composes its authored word
                // bit-reversed (the editor's convention), Off
                // composes 0, On composes all-ones; an explicit
                // tail item WINS over tails="off" (and tails=
                // then does not reach the other tail channel
                // either: it applies only when NO tail items
                // are present); a tails=-only mode zeroes both
                // tail words and leaves the heads at snapshot.
                static const char kDlsTestXml9[] =
                    "<DLS><Model vehicles=\"police\">"
                    "<Modes>"
                    "<Mode name=\"Stage 1\" tails=\"off\">"
                    "<Sequences>"
                    "<Item id=\"leftHeadLight\" "
                    "sequence=\"10101010101010101010101010101010\" />"
                    "<Item id=\"rightHeadLight\" "
                    "sequence=\"00000000000000000000000000000000\" />"
                    "<Item id=\"leftTailLight\" "
                    "sequence=\"01010101010101010101010101010101\" />"
                    "<Item id=\"rightTailLight\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "<Mode name=\"Stage 2\" tails=\"off\">"
                    "<Sequences>"
                    "<Item id=\"1\" "
                    "sequence=\"11111111111111111111111111111111\" />"
                    "</Sequences></Mode>"
                    "</Modes></Model></DLS>";
                DlsCfg parsedDls9;
                const bool dlsParse9Ok =
                    ParseDlsText(kDlsTestXml9, sizeof(kDlsTestXml9) - 1,
                                 "police", parsedDls9);
                {
                    uint32_t ht[4];
                    uint32_t lhSeq = 0, ltSeq = 0;
                    for (int32_t i = 0;
                         i < parsedDls9.stages[1].itemCount; ++i) {
                        const DlsSeqItem& it =
                            parsedDls9.stages[1].items[i];
                        if (it.kind == kDlsHeadL) lhSeq = it.seq;
                        if (it.kind == kDlsTailL) ltSeq = it.seq;
                    }
                    DlsComposeHeadTailWords(parsedDls9.stages[1],
                                            snapImg, ht);
                    HS_CHECK(dlsParse9Ok &&
                           ht[0] == DlsBitReverse32(lhSeq) &&
                           ht[0] != 0 && ht[0] != 0xFFFFFFFFu &&
                           ht[0] != snapImg[0x30 / 4] &&
                           ht[1] == 0 &&
                           ht[2] == DlsBitReverse32(ltSeq) &&
                           ht[2] != 0 && ht[3] == 0xFFFFFFFFu);
                    DlsComposeHeadTailWords(parsedDls9.stages[2],
                                            snapImg, ht);
                    HS_CHECK(ht[0] == snapImg[0x30 / 4] &&
                           ht[1] == snapImg[0x34 / 4] &&
                           ht[2] == 0 && ht[3] == 0);
                }
                // v23: stage-switch residue INCLUDING the
                // header words — the finals' Stage 0 (all-zero
                // head/tail) composed over Stage 2's image and
                // vice versa equals each composed over stock.
                {
                    uint32_t imgC[kDmSettingBlockSize / 4];
                    uint32_t imgD[kDmSettingBlockSize / 4];
                    bool htResidue = true;
                    for (uint64_t w = 0;
                         w < kDmSettingBlockSize / 4; ++w)
                        imgC[w] = imgD[w] = snapImg[w];
                    DlsComposeStageImage(finPolice.stages[2],
                                         snapImg, imgC);
                    DlsComposeStageImage(finPolice.stages[0],
                                         snapImg, imgC);
                    DlsComposeStageImage(finPolice.stages[0],
                                         snapImg, imgD);
                    for (uint64_t w = 0;
                         w < kDmSettingBlockSize / 4; ++w)
                        if (imgC[w] != imgD[w]) htResidue = false;
                    HS_CHECK(htResidue && imgD[0x30 / 4] == 0 &&
                           imgD[0x38 / 4] == 0);
                }
                HS_BATTERY("siren step + demand");
                // Phase 4: the siren runtime's per-leg
                // transition table (DlsSirenStep, pure). The
                // plan has NO siren write at all — engagement
                // is never a leg's business. Each leg is
                // independent: a pinned leg (native available)
                // writes its pin value, re-asserted; an Auto
                // MUTE leg asserts the manual toggle's stored
                // latent EVERY frame (2026-11-08 reliability
                // fix — the toggle governs any unforced stage,
                // and the pin-lift restore is that same
                // write); an Auto YIELD leg writes nothing
                // except its one restore write on the frame
                // its pin lifts (ACT_AS_IF -> the live
                // engagement); a pinned
                // leg whose native is missing is inert —
                // no write, no pin (fail-dark per leg).
                // The rows down to the effective-state check
                // are the LEGACY table (declaredFormat=false):
                // a legacy pin IS an ACT_AS_IF write, so it
                // raises actAsIfOwed, and its lift restores
                // exactly once. The amendment rows after them
                // (declaredFormat=true) pin the 2026-11-07
                // yield basis: a declared yield leg holds the
                // mod-internal state ONLY — it never writes
                // ACT_AS_IF, in either direction, whatever the
                // native's availability; an ACT_AS_IF write a
                // legacy pin left outstanding is still
                // restored exactly once (cleanup, not a pin).
                {
                    DlsSirenPlan sp;
                    // Auto / Auto, unpinned: the mute leg
                    // asserts the manual latent (either manual
                    // state); the yield leg writes nothing.
                    sp = DlsSirenStep(-1, -1, false, false,
                                      false, true, true, true,
                                      false, false);
                    HS_CHECK(sp.setMuted && !sp.mutedValue &&
                           !sp.setActAsIf &&
                           !sp.mutePinned && !sp.yieldPinned &&
                           !sp.actAsIfOwed);
                    sp = DlsSirenStep(-1, -1, false, false,
                                      true, true, true, true,
                                      false, false);
                    HS_CHECK(sp.setMuted && sp.mutedValue &&
                           !sp.setActAsIf &&
                           !sp.mutePinned && !sp.yieldPinned &&
                           !sp.actAsIfOwed);
                    // The bundle row (mute 1, yield 0): entry
                    // and steady are the same plan.
                    sp = DlsSirenStep(1, 0, false, false,
                                      false, true, true, true,
                                      false, false);
                    HS_CHECK(sp.setMuted && sp.mutedValue &&
                           sp.setActAsIf && !sp.actAsIfValue &&
                           sp.mutePinned && sp.yieldPinned &&
                           sp.actAsIfOwed);
                    sp = DlsSirenStep(1, 0, true, true,
                                      true, false, true, true,
                                      false, true);
                    HS_CHECK(sp.setMuted && sp.mutedValue &&
                           sp.setActAsIf && !sp.actAsIfValue &&
                           sp.mutePinned && sp.yieldPinned &&
                           sp.actAsIfOwed);
                    // Per-leg independence: mute pins while
                    // the yield leg lifts (restore = the live
                    // engagement) in the same frame.
                    sp = DlsSirenStep(1, -1, false, true,
                                      false, true, true, true,
                                      false, true);
                    HS_CHECK(sp.setMuted && sp.mutedValue &&
                           sp.mutePinned && sp.setActAsIf &&
                           sp.actAsIfValue && !sp.yieldPinned &&
                           !sp.actAsIfOwed);
                    // ...and the mirror: yield pins at 0
                    // while the mute leg lifts (restore =
                    // the manual latent, here unmuted).
                    sp = DlsSirenStep(-1, 0, true, false,
                                      false, true, true, true,
                                      false, false);
                    HS_CHECK(sp.setMuted && !sp.mutedValue &&
                           !sp.mutePinned && sp.setActAsIf &&
                           !sp.actAsIfValue && sp.yieldPinned &&
                           sp.actAsIfOwed);
                    // Fail-dark per leg: the mute pin's
                    // native missing leaves the mute leg
                    // untouched while the yield leg pins.
                    sp = DlsSirenStep(1, 0, false, false,
                                      false, true, false, true,
                                      false, false);
                    HS_CHECK(!sp.setMuted && !sp.mutePinned &&
                           sp.setActAsIf && !sp.actAsIfValue &&
                           sp.yieldPinned && sp.actAsIfOwed);
                    // Both natives missing: both legs inert.
                    sp = DlsSirenStep(1, 0, false, false,
                                      false, true, false, false,
                                      false, false);
                    HS_CHECK(!sp.setMuted && !sp.setActAsIf &&
                           !sp.mutePinned && !sp.yieldPinned &&
                           !sp.actAsIfOwed);
                    // Full Auto exit: both restores in one
                    // plan, values from the live reads.
                    sp = DlsSirenStep(-1, -1, true, true,
                                      true, true, true, true,
                                      false, true);
                    HS_CHECK(sp.setMuted && sp.mutedValue &&
                           !sp.mutePinned && sp.setActAsIf &&
                           sp.actAsIfValue && !sp.yieldPinned &&
                           !sp.actAsIfOwed);
                    sp = DlsSirenStep(-1, -1, true, true,
                                      false, false, true, true,
                                      false, true);
                    HS_CHECK(sp.setMuted && !sp.mutedValue &&
                           !sp.mutePinned && sp.setActAsIf &&
                           !sp.actAsIfValue && !sp.yieldPinned &&
                           !sp.actAsIfOwed);
                    // The state line's hasSirenOn
                    // arithmetic: the native state masked by
                    // the yield-off pin, nothing else — the
                    // runtime's presentation state. (Since
                    // the yield= retirement, 2026-11-13, no
                    // mod consumer reads a masked state: the
                    // helper that masked reads,
                    // DlsSirenEffectiveOn, is deleted.)
                    HS_CHECK(DlsSirenApplyLatch(true, false) &&
                           !DlsSirenApplyLatch(true, true) &&
                           !DlsSirenApplyLatch(false, false) &&
                           !DlsSirenApplyLatch(false, true));
                    // AMENDMENT (2026-11-07): a DECLARED
                    // yield pin at 0 with the mute leg Auto —
                    // the row a declared stock stage's bundle
                    // produces (the stock rule forces the
                    // mute demand Auto; the bundle's yield
                    // demand stands). The act-as-if native is
                    // even MISSING here: the leg never
                    // consults it. No act-as-if write, in
                    // either direction; the internal hold
                    // stands. (The Auto mute leg asserts the
                    // manual latent — unmuted here — as it
                    // does on every unforced stage since
                    // 2026-11-08.) The authored yield= leg
                    // that once fed this row from the police
                    // default's Stage 1 was retired
                    // 2026-11-13; the bundle is the demand's
                    // only yield source now.
                    sp = DlsSirenStep(-1, 0, false, false,
                                      false, true, true, false,
                                      true, false);
                    // (For pin 0 the shell's yieldOff IS
                    // yieldPinned — DlsSirenTick's derivation
                    // yieldPinned && yieldPin == 0.)
                    HS_CHECK(!sp.setActAsIf && sp.setMuted &&
                           !sp.mutedValue &&
                           !sp.mutePinned && sp.yieldPinned &&
                           !sp.actAsIfOwed &&
                           !DlsSirenApplyLatch(
                               true, sp.yieldPinned));
                    // A DECLARED yield pin at 1 likewise
                    // writes nothing and owes nothing — and
                    // masks nothing: the shell's yieldOff
                    // needs the pin at 0. (The demand no
                    // longer produces +1 since the yield=
                    // leg's retirement — the bundle resolves
                    // 0 or Auto only; the row pins the step's
                    // contract for the value.)
                    sp = DlsSirenStep(-1, 1, false, false,
                                      false, true, true, true,
                                      true, false);
                    HS_CHECK(!sp.setActAsIf && sp.yieldPinned &&
                           !sp.actAsIfOwed);
                    // A DECLARED stage taking over a vehicle
                    // a LEGACY pin wrote on: the outstanding
                    // write is restored exactly once (value =
                    // the live engagement) on the first
                    // frame, and the declared hold itself
                    // never writes — the frame after owes
                    // nothing and plans nothing.
                    sp = DlsSirenStep(-1, 0, false, true,
                                      false, true, true, true,
                                      true, true);
                    const bool dRestore = sp.setActAsIf &&
                                          sp.actAsIfValue &&
                                          !sp.actAsIfOwed &&
                                          sp.yieldPinned;
                    sp = DlsSirenStep(-1, 0, false, true,
                                      false, true, true, true,
                                      true, false);
                    HS_CHECK(dRestore && !sp.setActAsIf &&
                           sp.yieldPinned && !sp.actAsIfOwed);
                    // A DECLARED hold lifting (Auto) with a
                    // legacy write still outstanding: the
                    // restore fires once on the exit frame —
                    // value = the live engagement, here off —
                    // and the leg owes nothing after.
                    sp = DlsSirenStep(-1, -1, false, true,
                                      false, false, true, true,
                                      true, true);
                    HS_CHECK(sp.setActAsIf && !sp.actAsIfValue &&
                           !sp.yieldPinned && !sp.actAsIfOwed &&
                           sp.setMuted && !sp.mutedValue);
                }
                // Phase 4: the demand resolution
                // (DlsSirenDemand, pure): the bundle is the
                // mute leg's default source and the explicit
                // mute= leg overrides it; a stock stage's
                // mute demand is Auto (his settled
                // precedence) while its bundle yield demand
                // stands. The yield demand is the bundle's
                // alone since the yield= leg's retirement
                // (2026-11-13) — no leg remains to override
                // it, so the old leg-override row is
                // deleted here, not converted.
                {
                    int32_t mp = -2, yp = -2;
                    DlsMode dm;
                    dm.siren = 1; // bundle Off, leg absent
                    DlsSirenDemand(&dm, false, mp, yp);
                    HS_CHECK(mp == 1 && yp == 0);
                    dm.muteLeg = 0; // explicit overrides its leg
                    DlsSirenDemand(&dm, false, mp, yp);
                    HS_CHECK(mp == 0 && yp == 0);
                    DlsMode dm2; // leg only, no bundle
                    dm2.muteLeg = 1;
                    DlsSirenDemand(&dm2, false, mp, yp);
                    HS_CHECK(mp == 1 && yp == -1);
                    DlsSirenDemand(&dm2, true, mp, yp);
                    HS_CHECK(mp == -1 && yp == -1);
                    DlsMode dm3; // bundle Off on a stock
                                 // stage: mute forced Auto,
                                 // the bundle's yield
                                 // demand stands
                    dm3.siren = 1;
                    DlsSirenDemand(&dm3, true, mp, yp);
                    HS_CHECK(mp == -1 && yp == 0);
                    DlsSirenDemand(nullptr, false, mp, yp);
                    HS_CHECK(mp == -1 && yp == -1);
                }
                // v23, corrected: the siren state line's
                // shape, pinned exactly — the Off line is the
                // acceptance shape (system engaged, audio
                // muted, act-as-if off, effective state off).
                {
                    StrBuf sl;
                    DlsSirenStateLine(sl, 0, true, false, true,
                                      false, false, false, true);
                    const char* wantOff =
                        "siren state: stage=0 sirenOn=1 audioOn=0 "
                        "muted=1 actAsIf=0 hasSirenOn=0 toggle=0 "
                        "owner=stage-off";
                    bool shapeOk = sl.len ==
                        int32_t(sizeof("siren state: stage=0 "
                                       "sirenOn=1 audioOn=0 muted=1 "
                                       "actAsIf=0 hasSirenOn=0 "
                                       "toggle=0 owner=stage-off") -
                                1);
                    for (int32_t i = 0; shapeOk && wantOff[i]; ++i)
                        if (sl.buf[i] != wantOff[i]) shapeOk = false;
                    HS_CHECK(shapeOk);
                    StrBuf sl2;
                    DlsSirenStateLine(sl2, 3, true, false, true,
                                      true, true, true, false);
                    const char* wantAuto =
                        "siren state: stage=3 sirenOn=1 audioOn=0 "
                        "muted=1 actAsIf=1 hasSirenOn=1 toggle=1 "
                        "owner=toggle";
                    bool shapeOk2 = sl2.len ==
                        int32_t(sizeof("siren state: stage=3 "
                                       "sirenOn=1 audioOn=0 muted=1 "
                                       "actAsIf=1 hasSirenOn=1 "
                                       "toggle=1 owner=toggle") -
                                1);
                    for (int32_t i = 0; shapeOk2 && wantAuto[i];
                         ++i)
                        if (sl2.buf[i] != wantAuto[i])
                            shapeOk2 = false;
                    HS_CHECK(shapeOk2);
                }
                HS_BATTERY("attach + initial stage");
                // Stage 3 is the default stage on a car (his
                // rule, 2026-10-24 — the launch state): a fresh
                // instance and a fresh memory backend sit at
                // Stage 3 before any input, and DlsAttach lands
                // the instance there too.
                DlsInstance dlsProbe;
                DlsMemState dlsMemProbe;
                HS_CHECK(dlsProbe.stage == kDlsStageDefault &&
                       dlsMemProbe.apStage == kDlsStageDefault);
                DlsAttach(dlsProbe, 0, &parsedDls4, 1, 0, 1);
                HS_CHECK(dlsProbe.stage == kDlsStageDefault);
                // Phase 4: the embedded police config is the
                // declared-format default — its walk is the
                // declared {1, 2, 3} with the wrap at the last
                // stage back to Stage 1, a fresh attach lands
                // OFF, and its Stage 2 is an authored steady
                // stage (NOT canonical stock — declared files
                // do not canonicalize authored stages). The
                // pre-Phase-4 Stanier checks that stood here
                // asserted the SYNTHESIZED embedded Stage 0
                // look; the authored defaults' full readings
                // are asserted by the corpus block below.
                HS_CHECK(embPolice.cycleLen == 3 &&
                       embPolice.cycleStage[0] == 1 &&
                       embPolice.cycleStage[1] == 2 &&
                       embPolice.cycleStage[2] == 3 &&
                       DlsStageStep(&embPolice, 1, 1) == 2 &&
                       DlsStageStep(&embPolice, 2, 1) == 3 &&
                       DlsStageStep(&embPolice, 3, 1) == 1 &&
                       DlsStageStep(&embPolice, kDlsStageOff, 1) == 1 &&
                       DlsStageStep(&embPolice, 1, -1) == 3);
                HS_CHECK(embPolice.stages[2].present &&
                       !embPolice.stages[2].applyDefaultSiren &&
                       embPolice.stages[2].steadyOn &&
                       embPolice.stages[2].steadySet == 0x000864E1u &&
                       embPolice.stages[2].itemCount == 24);
                DlsAttach(dlsProbe, 0, &embPolice, 2, 0, 1);
                HS_CHECK(dlsProbe.stage == kDlsStageOff &&
                       DlsInitialStage(&embPolice) == kDlsStageOff &&
                       DlsInitialStage(&parsedDls4) ==
                           kDlsStageDefault);
                int32_t dlsSrc = 0, dlsSel = 0;
                const DlsCfg* sheriffCfg =
                    DlsResolve(0x9BAA707Cu, dlsSrc, dlsSel);
                HS_CHECK(sheriffCfg != nullptr &&
                       (dlsSrc == 1 || dlsSrc == 2));
                HS_BATTERY("corpus: 14 embedded defaults");
                // Phase 4 corpus: the 14 staged defaults
                // (docs/new-dls-defaults-2026-11-07) are the
                // shared fixture corpus with the SirenEditor
                // suite. Every file was read three ways during
                // the migration — the editor's own parser
                // (host-compiled), an independent grammar
                // model, and this parser — with zero field
                // disagreements; the per-file steady sets and
                // Stage 1 phase/colour counts baked below are
                // that agreed reading. Shape per file: three
                // declared stages, Stage 3 the declared stock
                // stage; Stage 1 = muted / Breathe off /
                // brightness 110 / 24 items;
                // Stage 2 = steady master on / brightness 110
                // / 24 items; Stage 3 = canonical stock.
                // (pullover= was authored 0/0/1 on the three
                // stages until its 2026-11-13 strip from the
                // defaults; the checks below now pin its
                // absence, -1, on every stage. yield= was
                // authored 0 on Stage 1 of every default
                // until its 2026-11-13 strip the same day;
                // the leg's field was removed whole, so no
                // struct reading remains to pin — the texts
                // carry no yield= at all, and the "yield
                // legacy attribute" battery below pins what
                // a file still carrying it does.)
                {
                    // EXPECTATION TABLE CORRECTED at the port
                    // (2026-11-08): as baked into the 6be8ac43
                    // boot test, the colors column read 16 for
                    // eleven configs, sheriff2's s2Set read
                    // 0x2421, and policeold2's phases read 6 —
                    // the shipped parser's readings (and a direct
                    // count over the authored XML in
                    // docs/new-dls-defaults-2026-11-07) agree
                    // with each other on all 14 x 4 cells and
                    // disagree with those baked cells, so the
                    // table was wrong, never the parser: the
                    // values below are the XML-counted ones
                    // (steady= list bits, Stage 1 phase=/color=
                    // attribute counts). The boot original would
                    // have reported this check FAILED on any
                    // completed boot.
                    static const struct {
                        const char* name;
                        uint32_t s1Set, s2Set;
                        int32_t phases, colors;
                    } kCorpus[14] = {
                        {"police", 0x00000021u, 0x000864E1u, 6, 16},
                        {"sheriff", 0x00000021u, 0x00086421u, 6, 16},
                        {"police2", 0x00000021u, 0x000024E1u, 6, 10},
                        {"police3", 0x00000009u, 0x00003999u, 4, 12},
                        {"police4", 0x00030000u, 0x00032800u, 8, 14},
                        {"fbi", 0x00030021u, 0x00032821u, 8, 14},
                        {"fbi2", 0x00030021u, 0x00032821u, 8, 12},
                        {"sheriff2", 0x00000021u, 0x00002721u, 6, 10},
                        {"pranger", 0x00000021u, 0x00002721u, 6, 10},
                        {"riot", 0x00000021u, 0x00002421u, 6, 10},
                        {"policeold1", 0x00000041u, 0x00000041u, 6, 6},
                        {"policeold2", 0x00000003u, 0x00000003u, 4, 4},
                        {"policet", 0x00000041u, 0x00000041u, 7, 7},
                        {"policeb", 0x0000000Cu, 0x00000C0Cu, 0, 10},
                    };
                    for (int ci = 0; ci < 14; ++ci) {
                        DlsCfg cc;
                        const DlsFleetModel* fm =
                            DlsFleetFor(kCorpus[ci].name);
                        if (fm) BuildEmbeddedDls(*fm, cc);
                        HS_CHECK(cc.valid && cc.hasDecl &&
                               cc.declCount == 3 &&
                               cc.stockStageNum == 3 &&
                               cc.cycleLen == 3 &&
                               cc.cycleStage[0] == 1 &&
                               cc.cycleStage[2] == 3 &&
                               cc.stages[1].muteLeg == 1 &&
                               cc.stages[1].pullover == -1 &&
                               !cc.stages[1].breatheOn &&
                               cc.stages[1].brightness == 110 &&
                               !cc.stages[1].steadyOn &&
                               cc.stages[1].itemCount == 24 &&
                               cc.stages[2].steadyOn &&
                               cc.stages[2].brightness == 110 &&
                               cc.stages[2].pullover == -1 &&
                               cc.stages[2].breatheOn &&
                               cc.stages[2].itemCount == 24 &&
                               cc.stages[3].applyDefaultSiren &&
                               cc.stages[3].pullover == -1 &&
                               cc.stages[3].itemCount == 0);
                        int32_t ph = 0, col = 0;
                        for (int32_t ii = 0;
                             ii < cc.stages[1].itemCount; ++ii) {
                            if (cc.stages[1].items[ii].phase >= 0)
                                ++ph;
                            if (cc.stages[1].items[ii].color >= 0)
                                ++col;
                        }
                        HS_CHECK(cc.stages[1].steadySet ==
                                   kCorpus[ci].s1Set &&
                               cc.stages[2].steadySet ==
                                   kCorpus[ci].s2Set &&
                               ph == kCorpus[ci].phases &&
                               col == kCorpus[ci].colors);
                    }
                    // ambulance / firetruk: NO embedded
                    // default by design (his settled answer) —
                    // the builder leaves the config invalid.
                    DlsCfg noCfg;
                    const DlsFleetModel* ambFm =
                        DlsFleetFor("ambulance");
                    if (ambFm) BuildEmbeddedDls(*ambFm, noCfg);
                    const DlsFleetModel* ftFm =
                        DlsFleetFor("firetruk");
                    DlsCfg noCfg2;
                    if (ftFm) BuildEmbeddedDls(*ftFm, noCfg2);
                    HS_CHECK(!noCfg.valid && !noCfg2.valid);
                }
                HS_BATTERY("pullover legacy attribute");
                // 2026-11-13 (his order): the per-stage
                // pullover= permission (DlsStagePulloverAllowed)
                // is DELETED — initiation is the runtime's
                // universal sounding rule, not a parse-time
                // property, so the old truth-table battery has
                // nothing left to assert and is replaced by
                // this one. What remains is the legacy
                // contract: a file carrying pullover= parses
                // whole, the values land as inert data (the
                // stock-stage canonicalization carry included)
                // and the stage walk never reads them.
                {
                    static const char kPullLegacy[] =
                        "<DLS><Model vehicles=\"police\">"
                        "<Stages><Stage index=\"1\"/>"
                        "<Stage index=\"2\" stock=\"1\"/></Stages>"
                        "<Modes>"
                        "<Mode name=\"Stage 1\" pullover=\"0\">"
                        "<Sequences><Item id=\"1\" "
                        "sequence=\"11111111111111111111111111111111\" />"
                        "</Sequences></Mode>"
                        "<Mode name=\"Stage 2\" pullover=\"1\">"
                        "</Mode></Modes>"
                        "</Model></DLS>";
                    DlsCfg pullCfg;
                    HS_CHECK(ParseDlsText(kPullLegacy,
                                        sizeof(kPullLegacy) - 1,
                                        "police", pullCfg) &&
                           pullCfg.hasDecl &&
                           pullCfg.stockStageNum == 2 &&
                           pullCfg.stages[1].pullover == 0 &&
                           pullCfg.stages[2].pullover == 1 &&
                           pullCfg.stages[2].applyDefaultSiren &&
                           DlsStageStep(&pullCfg, 2, 1) == 1 &&
                           DlsStageStep(&pullCfg, 1, 1) == 2);
                }
                HS_BATTERY("yield legacy attribute");
                // 2026-11-13 (his order): yield= is RETIRED
                // whole — the stage-model field, the parse
                // and the demand's leg resolution are all
                // removed, so a file carrying the attribute
                // parses exactly as the same file with it
                // deleted: the values land NOWHERE (no field
                // stores them), a mode carrying only yield=
                // does not count present, the stock-stage
                // canonicalization has nothing to carry, and
                // DlsSirenDemand resolves the yield demand
                // from the siren= bundle alone (absent in
                // this fixture, so Auto on every stage, the
                // stock stage included). The stage walk
                // steps over the stages unread, as it does
                // over any ignored text.
                {
                    static const char kYieldLegacy[] =
                        "<DLS><Model vehicles=\"police\">"
                        "<Stages><Stage index=\"1\"/>"
                        "<Stage index=\"2\" stock=\"1\"/>"
                        "<Stage index=\"3\"/></Stages>"
                        "<Modes>"
                        "<Mode name=\"Stage 1\" yield=\"0\">"
                        "<Sequences><Item id=\"1\" "
                        "sequence=\"11111111111111111111111111111111\" />"
                        "</Sequences></Mode>"
                        "<Mode name=\"Stage 2\" yield=\"1\">"
                        "</Mode>"
                        "<Mode name=\"Stage 3\" yield=\"1\">"
                        "</Mode></Modes>"
                        "</Model></DLS>";
                    DlsCfg yieldCfg;
                    int32_t mp = -2, yp = -2;
                    HS_CHECK(ParseDlsText(kYieldLegacy,
                                        sizeof(kYieldLegacy) - 1,
                                        "police", yieldCfg) &&
                           yieldCfg.hasDecl &&
                           yieldCfg.stockStageNum == 2 &&
                           yieldCfg.stages[1].present &&
                           !yieldCfg.stages[3].present &&
                           yieldCfg.stages[2].applyDefaultSiren &&
                           DlsStageStep(&yieldCfg, 1, 1) == 2 &&
                           DlsStageStep(&yieldCfg, 2, 1) == 3 &&
                           DlsStageStep(&yieldCfg, 3, 1) == 1);
                    DlsSirenDemand(&yieldCfg.stages[1], false,
                                   mp, yp);
                    HS_CHECK(mp == -1 && yp == -1);
                    DlsSirenDemand(&yieldCfg.stages[2], true,
                                   mp, yp);
                    HS_CHECK(mp == -1 && yp == -1);
                }
                HS_BATTERY("declaration edge forms");
                // Phase 4: declaration edge forms. A gapped
                // declaration reads as ABSENT (the file falls
                // back to legacy semantics whole); two
                // defaults reject the file; the pre-removal
                // zero-based form is accepted with Stage 0
                // dropped whole; a five-stage declaration
                // walks and wraps at five.
                {
                    static const char kDeclGap[] =
                        "<DLS><Model vehicles=\"police\">"
                        "<Stages><Stage index=\"1\"/>"
                        "<Stage index=\"3\"/></Stages>"
                        "<Modes><Mode name=\"Stage 1\">"
                        "<Sequences><Item id=\"1\" "
                        "sequence=\"11111111111111111111111111111111\" />"
                        "</Sequences></Mode></Modes>"
                        "</Model></DLS>";
                    DlsCfg gapCfg;
                    HS_CHECK(ParseDlsText(kDeclGap,
                                        sizeof(kDeclGap) - 1,
                                        "police", gapCfg) &&
                           !gapCfg.hasDecl && gapCfg.cycleLen == 4 &&
                           gapCfg.stages[3].applyDefaultSiren);
                    static const char kDeclTwoDef[] =
                        "<DLS><Model vehicles=\"police\">"
                        "<Stages><Stage index=\"1\" default=\"1\"/>"
                        "<Stage index=\"2\" default=\"1\"/></Stages>"
                        "<Modes><Mode name=\"Stage 1\">"
                        "<Sequences><Item id=\"1\" "
                        "sequence=\"11111111111111111111111111111111\" />"
                        "</Sequences></Mode></Modes>"
                        "</Model></DLS>";
                    DlsCfg twoCfg;
                    HS_CHECK(!ParseDlsText(kDeclTwoDef,
                                         sizeof(kDeclTwoDef) - 1,
                                         "police", twoCfg));
                    static const char kDeclZero[] =
                        "<DLS><Model vehicles=\"police\">"
                        "<Stages><Stage index=\"0\"/>"
                        "<Stage index=\"1\"/>"
                        "<Stage index=\"2\"/></Stages>"
                        "<Modes>"
                        "<Mode name=\"Stage 0\"><Sequences>"
                        "<Item id=\"1\" "
                        "sequence=\"11111111111111111111111111111111\" />"
                        "</Sequences></Mode>"
                        "<Mode name=\"Stage 1\" breathe=\"0\">"
                        "<Sequences><Item id=\"2\" "
                        "sequence=\"10101010101010101010101010101010\" />"
                        "</Sequences></Mode></Modes>"
                        "</Model></DLS>";
                    DlsCfg zeroCfg;
                    HS_CHECK(ParseDlsText(kDeclZero,
                                        sizeof(kDeclZero) - 1,
                                        "police", zeroCfg) &&
                           zeroCfg.hasDecl &&
                           zeroCfg.declCount == 2 &&
                           zeroCfg.stockStageNum == -1 &&
                           zeroCfg.cycleLen == 2 &&
                           zeroCfg.cycleStage[0] == 1 &&
                           zeroCfg.cycleStage[1] == 2 &&
                           zeroCfg.dormantModes == 1 &&
                           zeroCfg.stages[0].itemCount == 0 &&
                           zeroCfg.stages[1].itemCount == 1 &&
                           !zeroCfg.stages[1].breatheOn &&
                           !zeroCfg.stages[2].present);
                    static const char kDeclFive[] =
                        "<DLS><Model vehicles=\"police\">"
                        "<Stages><Stage index=\"1\"/>"
                        "<Stage index=\"2\"/>"
                        "<Stage index=\"3\"/>"
                        "<Stage index=\"4\"/>"
                        "<Stage index=\"5\" stock=\"1\"/></Stages>"
                        "<Modes>"
                        "<Mode name=\"Stage 1\" breathe=\"false\">"
                        "<Sequences><Item id=\"1\" "
                        "sequence=\"11111111111111111111111111111111\" />"
                        "</Sequences></Mode>"
                        "<Mode name=\"Stage 5\" pullover=\"0\">"
                        "<Sequences><Item id=\"1\" "
                        "sequence=\"10101010101010101010101010101010\" />"
                        "</Sequences></Mode></Modes>"
                        "</Model></DLS>";
                    DlsCfg fiveCfg;
                    HS_CHECK(ParseDlsText(kDeclFive,
                                        sizeof(kDeclFive) - 1,
                                        "police", fiveCfg) &&
                           fiveCfg.hasDecl &&
                           fiveCfg.declCount == 5 &&
                           fiveCfg.stockStageNum == 5 &&
                           fiveCfg.cycleLen == 5 &&
                           DlsStageStep(&fiveCfg, 5, 1) == 1 &&
                           DlsStageStep(&fiveCfg, 1, -1) == 5 &&
                           fiveCfg.stages[5].applyDefaultSiren &&
                           fiveCfg.stages[5].pullover == 0 &&
                           fiveCfg.stages[1].breatheOn &&
                           DlsInitialStage(&fiveCfg) ==
                               kDlsStageOff);
                    // A stock stage with no stock Mode at
                    // all still canonicalizes, and its absent
                    // pullover= stays absent as data (the
                    // attribute has had no reader since the
                    // permission's 2026-11-13 removal — this
                    // check asserted the deleted permission's
                    // stock-stage row before).
                    static const char kDeclStockAbsent[] =
                        "<DLS><Model vehicles=\"police\">"
                        "<Stages><Stage index=\"1\"/>"
                        "<Stage index=\"2\" stock=\"1\"/></Stages>"
                        "<Modes><Mode name=\"Stage 1\">"
                        "<Sequences><Item id=\"1\" "
                        "sequence=\"11111111111111111111111111111111\" />"
                        "</Sequences></Mode></Modes>"
                        "</Model></DLS>";
                    DlsCfg saCfg;
                    HS_CHECK(ParseDlsText(kDeclStockAbsent,
                                        sizeof(kDeclStockAbsent) - 1,
                                        "police", saCfg) &&
                           saCfg.stages[2].applyDefaultSiren &&
                           saCfg.stages[2].pullover == -1);
                }
                HS_BATTERY("declared compose V2");
                // Phase 4: the declared-format compose (§4
                // recipe). The snapshot is synthetic: colour
                // 0xFF804020, corona float 0.5, speed 1.5f —
                // the constants below are the recipe's exact
                // float results (peak from the AUTHORED delta
                // is the 2026-11-07 direction-fix case).
                {
                    static uint32_t snap[kDmSettingBlockSize / 4];
                    for (int32_t w = 0;
                         w < int32_t(kDmSettingBlockSize / 4); ++w)
                        snap[w] = 0;
                    const DlsMode& s1 = embPolice.stages[1];
                    uint32_t flash = 0, phase = 0, f18 = 0, speed = 0,
                             tail = 0, corona = 0, color = 0;
                    // Light 0 (id 1): Stage 1 is Breathe off,
                    // so a non-member holds at its peak start;
                    // its authored colour scales at 110 and
                    // its corona scales from the snapshot.
                    const int32_t b0 = (0x48 + 0 * 0x48) / 4;
                    snap[b0 + 0x38 / 4] = 0xFF804020u;
                    snap[b0 + 0x28 / 4] = 0x3F000000u;
                    snap[b0 + 0x1C / 4] = 0x3FC00000u;
                    DlsComposeLightWordsV2(s1, 0, snap, flash, phase,
                                           f18, speed, tail, corona,
                                           color);
                    HS_CHECK(flash == 0xAAAAAAAAu &&
                           phase == 0x4048F5C2u &&
                           f18 == 0x40490FDBu &&
                           speed == 0x3FC00000u &&
                           corona == 0x3F0CCCCDu &&
                           color == 0xFFFF4F00u);
                    // A steady member whose item authors its
                    // phase: the peak start comes from the
                    // AUTHORED delta (3.14), not the snapshot's.
                    DlsMode member = s1;
                    member.steadyOn = true;
                    member.steadySet = (1u << 5);
                    member.breatheOn = true;
                    const int32_t b5 = (0x48 + 5 * 0x48) / 4;
                    snap[b5 + 0x38 / 4] = 0xFF804020u;
                    snap[b5 + 0x28 / 4] = 0x3F000000u;
                    snap[b5 + 0x24 / 4] = 0x00010000u;
                    snap[b5 + 0x14 / 4] = 0x11111111u;
                    DlsComposeLightWordsV2(member, 5, snap, flash,
                                           phase, f18, speed, tail,
                                           corona, color);
                    HS_CHECK(f18 == 0x3C027B2Bu && speed == 0 &&
                           tail == 0 && phase == 0x4048F5C2u &&
                           color == 0xFFFF4F00u);
                    // The same member with NO authored phase
                    // and a reversed stock direction: the
                    // stagger runs (20 - idx) x stock delta.
                    for (int32_t ii = 0; ii < member.itemCount;
                         ++ii)
                        if (member.items[ii].kind == 0 &&
                            member.items[ii].id == 6)
                            member.items[ii].phase = -1;
                    snap[b5 + 0x14 / 4] = 0x3F000000u;
                    snap[b5 + 0x24 / 4] = 0x00000100u;
                    DlsComposeLightWordsV2(member, 5, snap, flash,
                                           phase, f18, speed, tail,
                                           corona, color);
                    HS_CHECK(f18 == 0x3FF65F20u &&
                           phase == 0x3F000000u);
                    // The authored-colour presence the white-
                    // lamp carve-out reads at apply time.
                    // (2026-11-14 final defaults: police Stage 2
                    // id 1 now authors LED red FF0300, so it is
                    // the positive; id 2 authors nothing and
                    // stays the negative control.)
                    HS_CHECK(DlsModeAuthorsColor(s1, 0) &&
                           DlsModeAuthorsColor(s1, 10) &&
                           DlsModeAuthorsColor(
                               embPolice.stages[2], 0) &&
                           !DlsModeAuthorsColor(
                               embPolice.stages[2], 1));
                }
                // Phase 4 amendment (2026-11-07): the
                // direction x steady parity pin at the
                HS_BATTERY("Stanier shared corpus (V2 bit-exact)");
                // SHARED-CORPUS level — the real Stanier
                // numbers, not the synthetic snapshot above.
                // The snapshot is the REAL stock setting-13
                // table, transcribed VERBATIM (header + all
                // 20 records) from the SirenEditor host
                // harness's kStanHeader / kStanRecords
                // (sireneditor/tests/host/harness.cpp), which
                // transcribed it from StarkillerVv's session
                // log of 2026-11-07 (the "header 13" and
                // "record 13 N" dump lines) — the fixture
                // behind DIRECTION-LIGHT2-DIAGNOSIS-2026-11-07.
                // Nothing here is synthesized: light 2's
                // record is the diagnosed one (stock delta 0;
                // tail word 0x00010102 — direction byte set,
                // so its stagger count is 20 - 1 = 19, odd).
                // His diagnosed state — steady members {1-6}
                // with Direction Back (phase= 314, riding the
                // police default's Stage 1 items) — is
                // composed two ways: the member class (steady
                // master on, set {1..6}, breathe on) and
                // Stage 1 exactly as authored (steady master
                // off, breathe off: all six take the
                // peak-start-only class). The game's frozen
                // angle for a peak-class lamp is start +
                // stagger(LIVE delta); post-fix every lamp
                // must freeze on the peak — angle == pi,
                // corona multiplier 0.5000. Under the retired
                // stock-delta rule light 2's start was
                // 0x40490FDB and its angle 6.2529: multiplier
                // 0.0000, dark from every side.
                {
                    static const uint32_t kStanHeader[18] = {
                        0x00000014, 0xFB003CC0, 0x00000037,
                        0x0000000D, 0x3F800000, 0x41200000,
                        0x41200000, 0x4012995B, 0x428C0000,
                        0x00000000, 0xBEED5DA8, 0x000000DC,
                        0x00000000, 0x00000000, 0x55555555,
                        0xAAAAAAAA, 0x02020101, 0xFFFFFF01,
                    };
                    static const uint32_t kStanRecords[20][18] = {
                        {  // light 1
                            0x00000000, 0x00000000, 0x40400000, 0xFFFFFFFF, 0x00010001, 0x3FC90FD8,
                            0x4096CBE4, 0x3F800000, 0x55555555, 0x00010102, 0x42480000, 0x3F8CCCCD,
                            0x3E4CCCCD, 0x00000000, 0xFFFF0A0A, 0x3F800000, 0x00010200, 0x00010101,
                        },
                        {  // light 2
                            0x00000000, 0x00000000, 0x40400000, 0xFFFFFFFF, 0x00010001, 0x00000000,
                            0x00000000, 0x00000000, 0xAAAD552A, 0x00010102, 0x42480000, 0x3F8CCCCD,
                            0x3E4CCCCD, 0x00000000, 0xFFFF0300, 0x3F000000, 0x00010200, 0x00010001,
                        },
                        {  // light 3
                            0x00000000, 0x00000000, 0x40400000, 0xFFFFFFFF, 0x00010001, 0x40490FDC,
                            0x00000000, 0x00000000, 0x5555552B, 0x00010102, 0x42480000, 0x3F8CCCCD,
                            0x3E4CCCCD, 0x00000000, 0xFFFF0300, 0x3F000000, 0x00010200, 0x00010001,
                        },
                        {  // light 4
                            0xBC23D70A, 0x00000000, 0x40400000, 0xFFFFFFFF, 0x00010001, 0x40490FDC,
                            0x00000000, 0x00000000, 0xAAAAAAB5, 0x00010002, 0x42480000, 0x3F8CCCCD,
                            0x3E19999A, 0x00000000, 0xFF000AFF, 0x3F800000, 0x00010201, 0x00010001,
                        },
                        {  // light 5
                            0xBC23D70A, 0x00000000, 0x40400000, 0xFFFFFFFF, 0x00010001, 0x00000000,
                            0x00000000, 0x00000000, 0x555AAA55, 0x00010002, 0x42480000, 0x3F8CCCCD,
                            0x3E19999A, 0x00000000, 0xFF000AFF, 0x3F800000, 0x00010201, 0x00010001,
                        },
                        {  // light 6
                            0xBC23D70A, 0x00000000, 0x40400000, 0xFFFFFFFF, 0x00010001, 0x4096CBE4,
                            0x00000000, 0x00000000, 0xAAAAAAAA, 0x00010002, 0x42480000, 0x3F8CCCCD,
                            0x3E19999A, 0x00000000, 0xFF000AFF, 0x3F800000, 0x00010201, 0x00010101,
                        },
                        {  // light 7
                            0x00000000, 0x00000000, 0x40400000, 0xFFFFFFFF, 0x00010001, 0x00000000,
                            0x00000000, 0x00000000, 0x55555555, 0x00010103, 0x42480000, 0x3F8CCCCD,
                            0x3E19999A, 0x00000000, 0xFFFF0300, 0x3F000000, 0x00010200, 0x00010001,
                        },
                        {  // light 8
                            0xBC23D70A, 0x00000000, 0x40400000, 0xFFFFFFFF, 0x00010001, 0x00000000,
                            0x00000000, 0x00000000, 0xAAAAAAAA, 0x00010003, 0x42480000, 0x3F8CCCCD,
                            0x3E19999A, 0x00000000, 0xFF000AFF, 0x3F800000, 0x00010201, 0x00010001,
                        },
                        {  // light 9
                            0x00000000, 0x00000000, 0x40400000, 0xFFFFFFFF, 0x00010001, 0x00000000,
                            0x00000000, 0x00000000, 0xAAAAAAAA, 0x00010102, 0x42480000, 0x3F8CCCCD,
                            0x3E19999A, 0x00000000, 0xFFFF0300, 0x3F000000, 0x00010200, 0x00010001,
                        },
                        {  // light 10
                            0xBC23D70A, 0x00000000, 0x40400000, 0xFFFFFFFF, 0x00010001, 0x00000000,
                            0x00000000, 0x00000000, 0x55555555, 0x00010002, 0x42480000, 0x3F8CCCCD,
                            0x3E19999A, 0x00000000, 0xFF000AFF, 0x3F800000, 0x00010201, 0x00010001,
                        },
                        {  // light 11
                            0x00000000, 0x00000000, 0x40400000, 0xFFFFFFFF, 0x00010001, 0x40490FDC,
                            0x00000000, 0x00000000, 0x55557D55, 0x00010102, 0x42480000, 0x3F8CCCCD,
                            0x3E4CCCCD, 0x00000000, 0xFFFF0300, 0x3F800000, 0x00010200, 0x00010001,
                        },
                        {  // light 12
                            0x00000000, 0x00000000, 0x40400000, 0xFFFFFFFF, 0x00010001, 0x40490FDC,
                            0x00000000, 0x00000000, 0xAAAAAAAA, 0x00010102, 0x42480000, 0x3F8CCCCD,
                            0x3E19999A, 0x00000000, 0xFFFF0300, 0x3F000000, 0x00010200, 0x00010001,
                        },
                        {  // light 13
                            0xBC23D70A, 0x00000000, 0x40400000, 0xFFFFFFFF, 0x00010001, 0x4046043E,
                            0x00000000, 0x00000000, 0xAAAAAAAA, 0x00010002, 0x42480000, 0x3F8CCCCD,
                            0x3E19999A, 0x00000000, 0xFF000AFF, 0x3F800000, 0x00010201, 0x00010001,
                        },
                        {  // light 14
                            0xBC23D70A, 0x00000000, 0x40400000, 0xFFFFFFFF, 0x00010001, 0x40490FDC,
                            0x00000000, 0x00000000, 0x55555555, 0x00010002, 0x42480000, 0x3F8CCCCD,
                            0x3E19999A, 0x00000000, 0xFF000AFF, 0x3F800000, 0x00010201, 0x00010001,
                        },
                        {  // light 15
                            0x00000000, 0x40490FDC, 0x3F000000, 0xFFFFFFFF, 0x00010001, 0x00000000,
                            0x00000000, 0x00000000, 0xFFFFFFFF, 0x00010101, 0x42480000, 0x3F8CCCCD,
                            0x3E4CCCCD, 0x00000000, 0xFFFF0300, 0x3F000000, 0x01000200, 0x00010100,
                        },
                        {  // light 16
                            0x00000000, 0x40860A91, 0x3F000000, 0xFFFFFFFF, 0x00010001, 0x00000000,
                            0x00000000, 0x00000000, 0xFFFFFFFF, 0x00010102, 0x42480000, 0x3F8CCCCD,
                            0x3E4CCCCD, 0x00000000, 0xFFFF0300, 0x3F000000, 0x01000200, 0x00010000,
                        },
                        {  // light 17
                            0x00000000, 0x40A78D37, 0x3F000000, 0xFFFFFFFF, 0x00010001, 0x00000000,
                            0x00000000, 0x00000000, 0xFFFFFFFF, 0x00010102, 0x42480000, 0x3F8CCCCD,
                            0x3E4CCCCD, 0x00000000, 0xFFFF0300, 0x3F000000, 0x01000200, 0x00010000,
                        },
                        {  // light 18
                            0x00000000, 0x40860A91, 0x3F000000, 0xFFFFFFFF, 0x00010101, 0x00000000,
                            0x00000000, 0x00000000, 0xFFFFFFFF, 0x00010102, 0x42480000, 0x3F8CCCCD,
                            0x3E4CCCCD, 0x00000000, 0xFF000AFF, 0x3F800000, 0x01000200, 0x00010000,
                        },
                        {  // light 19
                            0x00000000, 0x40A78D37, 0x3F000000, 0xFFFFFFFF, 0x00010101, 0x00000000,
                            0x00000000, 0x00000000, 0xFFFFFFFF, 0x00010102, 0x42480000, 0x3F8CCCCD,
                            0x3E4CCCCD, 0x00000000, 0xFF000AFF, 0x3F800000, 0x01000200, 0x00010000,
                        },
                        {  // light 20
                            0x00000000, 0x00000000, 0x42480000, 0xFFFFFFFF, 0x00010101, 0x00000000,
                            0x00000000, 0x00000000, 0xFFFFFFFF, 0x00010102, 0x42480000, 0x3F8CCCCD,
                            0x3E4CCCCD, 0x00000000, 0xFF000AFF, 0x3F800000, 0x01000200, 0x00010100,
                        },
                    };
                    static uint32_t stanSnap[kDmSettingBlockSize / 4];
                    for (int32_t w = 0;
                         w < int32_t(kDmSettingBlockSize / 4); ++w)
                        stanSnap[w] = 0;
                    for (int32_t i = 0; i < 18; ++i)
                        stanSnap[i] = kStanHeader[i];
                    for (int32_t li = 0; li < 20; ++li)
                        for (int32_t j = 0; j < 18; ++j)
                            stanSnap[18 + li * 18 + j] =
                                kStanRecords[li][j];
                    // The editor's expected peak words under
                    // the effective-delta rule — its fixed
                    // EdSteadyPeakF18Word over this same table
                    // (the formula's fidelity is proven by the
                    // retired rule reproducing the diagnosis
                    // report's six pre-fix words bit-for-bit
                    // on this table: 40490FF5, 40490FDB,
                    // 40490FC2, 40C90FD9, 40490FDB, 4096CBE4).
                    // Light 2's word — 0x3CF7EA04 — is the pin
                    // that matters: the retired rule's
                    // 0x40490FDB froze it on the corona zero.
                    static const uint32_t kStanPeak[6] = {
                        0x404B19C7u, 0x3CF7EA04u, 0x404AE596u,
                        0x3B9C93CDu, 0x4049783Du, 0x3C027B2Bu};
                    const DlsMode& p1 = embPolice.stages[1];
                    DlsMode memberStan = p1;
                    memberStan.steadyOn = true;
                    memberStan.steadySet = 0x3Fu;  // lights 1-6
                    memberStan.breatheOn = true;
                    bool bitsOk = true, angOkM = true,
                         angOkA = true;
                    uint32_t aF18Light2 = 0;
                    for (int32_t li = 0; li < 6; ++li) {
                        uint32_t fl = 0, ph = 0, f18 = 0,
                                 spdW = 0, ta = 0, co = 0,
                                 col = 0;
                        DlsComposeLightWordsV2(memberStan, li,
                                               stanSnap, fl, ph,
                                               f18, spdW, ta, co,
                                               col);
                        if (ph != 0x4048F5C2u ||
                            f18 != kStanPeak[li])
                            bitsOk = false;
                        const uint32_t tailW =
                            stanSnap[(0x48 + li * 0x48) / 4 +
                                     0x24 / 4];
                        const double kk =
                            ((tailW >> 8) & 0xFFu) != 0
                                ? double(20 - li)
                                : double(li);
                        union {
                            float f;
                            uint32_t u;
                        } cvt;
                        cvt.u = ph;
                        const double delta = double(cvt.f);
                        // Frozen angle of the member-class
                        // word: start + stagger(live delta),
                        // wrapped to [0, 2pi).
                        cvt.u = f18;
                        double ang =
                            double(cvt.f) + kk * delta;
                        double q = ang / 6.283185307179586;
                        double t = q >= 0.0
                                       ? double(int64_t(q))
                                       : -double(int64_t(-q));
                        ang -= t * 6.283185307179586;
                        if (ang < 0.0) ang += 6.283185307179586;
                        double dAng = ang - 3.141592653589793;
                        if (dAng < 0.0) dAng = -dAng;
                        if (dAng >= 0.01) angOkM = false;
                        // Stage 1 as authored: the same lamp
                        // through the peak-start-only class.
                        uint32_t f18a = 0;
                        DlsComposeLightWordsV2(p1, li, stanSnap,
                                               fl, ph, f18a,
                                               spdW, ta, co, col);
                        if (li == 1) aF18Light2 = f18a;
                        cvt.u = f18a;
                        ang = double(cvt.f) + kk * delta;
                        q = ang / 6.283185307179586;
                        t = q >= 0.0 ? double(int64_t(q))
                                     : -double(int64_t(-q));
                        ang -= t * 6.283185307179586;
                        if (ang < 0.0) ang += 6.283185307179586;
                        dAng = ang - 3.141592653589793;
                        if (dAng < 0.0) dAng = -dAng;
                        if (dAng >= 0.01) angOkA = false;
                    }
                    // The six composed peak words, bit-exact
                    // (member class, Direction Back authored).
                    HS_CHECK(bitsOk);
                    // Every lamp freezes on the peak in the
                    // member class (angle pi; multiplier
                    // 0.5000 follows from the angle — the
                    // curve is flat at its max there).
                    HS_CHECK(angOkM);
                    // ...and in Stage 1's own peak-start-only
                    // class, light 2's word bit-exact there
                    // too (0x3CF7EA04, not the retired
                    // 0x40490FDB).
                    HS_CHECK(angOkA && aF18Light2 == 0x3CF7EA04u);
                }
                HS_BATTERY("forcer decisions");
                // Phase 4: the breathe forcer's pure
                // decisions. beat 0 puts step bit 0x80000000
                // on light 0's sequence: its stamp is the
                // fresh stamp, every other non-member's is
                // fresh - 100 s; members are never driven.
                // The locate heartbeat (DlsForceLocStep) is
                // silent inside the first interval on either
                // clock, then reports the failure kind's form
                // (1 header, 2 siren ptr, 3 no entity,
                // 4 not writable; 0 = wait).
                {
                    uint32_t seq[20];
                    for (int i = 0; i < 20; ++i) seq[i] = 0;
                    seq[0] = 0x80000000u;
                    DlsForcePlan fp;
                    DlsForceDecide(seq, 0, true, 0, 5000, fp);
                    HS_CHECK(fp.driveMask == 0xFFFFFu &&
                           fp.stamp[0] == 5000u &&
                           fp.stamp[1] == 5000u - 100000u);
                    DlsForceDecide(seq, 1u, true, 0, 5000, fp);
                    HS_CHECK(fp.driveMask == 0xFFFFEu &&
                           fp.stamp[0] == 0);
                    DlsForceDecide(seq, 0, false, 0, 5000, fp);
                    const bool breatheOnQuiet = fp.driveMask == 0;
                    DlsForceDecide(seq, 0, true, -1, 5000, fp);
                    HS_CHECK(breatheOnQuiet && fp.driveMask == 0);
                    HS_CHECK(DlsForceLocStep(2, 0, 0) == 0 &&
                           DlsForceLocStep(2, 2000, 500) == 0 &&
                           DlsForceLocStep(2, 2000, 2000) == 2 &&
                           DlsForceLocStep(1, 2000, 2000) == 3 &&
                           DlsForceLocStep(5, 2000, 2000) == 1 &&
                           DlsForceLocStep(6, 2000, 2000) == 4 &&
                           DlsForceLocStep(0, 2000, 2000) == 0);
                    HS_CHECK(DlsForceCacheHit(0x1000, 0xAAAA, 13,
                                            0xAAAA, 13) &&
                           !DlsForceCacheHit(0, 0xAAAA, 13,
                                             0xAAAA, 13) &&
                           !DlsForceCacheHit(0x1000, 0xAAAA, 13,
                                             0xAAAA, 12) &&
                           DlsForceHeaderPlausible(0x1000, 0x1000,
                                                   0x190) &&
                           !DlsForceHeaderPlausible(0x1000, 0x1000,
                                                    0));
                }
                HS_BATTERY("tone step (ELS-way selection)");
                // The ELS-way selection machine (2026-11-09,
                // 5-tone ladder 2026-11-15): tap cycles
                // Wail -> Wail 2 -> Yelp -> Yelp 2 ->
                // Priority -> Wail; Wail 2 is a rest tone
                // (enterBurst with NO deadline — it asserts
                // until the next tap or reset); the bursts
                // enter on the counter that names the child
                // the game picks at FAST loop creation
                // (1 = FAST child, 0 = priority) with their
                // data durations (8000 / 8000 / 4000 ms);
                // burst-to-burst steps BOTH release and
                // re-enter (the playing loop must fall and be
                // re-created); expiry and reset land on Wail
                // with a release iff a burst was live; and an
                // unlisted event is no event — the selection
                // persisting across stage changes is exactly
                // that: the step has no stage input, so
                // nothing but tap / expiry / reset can move
                // it. The yelps' sounds are NOT the
                // counter's doing — the counter cannot tell
                // them apart (the stock mux sends 2/3 to
                // WARNING); the set re-point is what
                // distinguishes the three FAST-child tones,
                // and the step's counters are 1/1/1/0.
                {
                    DlsTonePlan tp;
                    tp = DlsToneStep(kDlsToneWail, kDlsToneEvTap);
                    HS_CHECK(tp.tone == kDlsToneWail2 &&
                             tp.enterBurst && !tp.release &&
                             tp.noDeadline && tp.counter == 1 &&
                             tp.burstMs == 0);
                    tp = DlsToneStep(kDlsToneWail2, kDlsToneEvTap);
                    HS_CHECK(tp.tone == kDlsToneYelp &&
                             tp.enterBurst && tp.release &&
                             !tp.noDeadline && tp.counter == 1 &&
                             tp.burstMs == kDlsToneYelpMs &&
                             tp.burstMs == 8000);
                    tp = DlsToneStep(kDlsToneYelp, kDlsToneEvTap);
                    HS_CHECK(tp.tone == kDlsToneYelp2 &&
                             tp.enterBurst && tp.release &&
                             !tp.noDeadline && tp.counter == 1 &&
                             tp.burstMs == kDlsToneYelp2Ms &&
                             tp.burstMs == 8000);
                    tp = DlsToneStep(kDlsToneYelp2, kDlsToneEvTap);
                    HS_CHECK(tp.tone == kDlsTonePriority &&
                             tp.enterBurst && tp.release &&
                             !tp.noDeadline && tp.counter == 0 &&
                             tp.burstMs == kDlsTonePriorityMs &&
                             tp.burstMs == 4000);
                    tp = DlsToneStep(kDlsTonePriority,
                                     kDlsToneEvTap);
                    HS_CHECK(tp.tone == kDlsToneWail &&
                             !tp.enterBurst && tp.release &&
                             !tp.noDeadline);
                    // the full cycle returns to Wail
                    tp = DlsToneStep(
                        DlsToneStep(
                            DlsToneStep(
                                DlsToneStep(
                                    DlsToneStep(kDlsToneWail,
                                                kDlsToneEvTap)
                                        .tone,
                                    kDlsToneEvTap)
                                        .tone,
                                kDlsToneEvTap)
                                    .tone,
                            kDlsToneEvTap)
                                .tone,
                        kDlsToneEvTap);
                    HS_CHECK(tp.tone == kDlsToneWail);
                    // burst expiry, all three bursts
                    tp = DlsToneStep(kDlsToneYelp,
                                     kDlsToneEvExpired);
                    HS_CHECK(tp.tone == kDlsToneWail &&
                             tp.release && !tp.enterBurst);
                    tp = DlsToneStep(kDlsToneYelp2,
                                     kDlsToneEvExpired);
                    HS_CHECK(tp.tone == kDlsToneWail &&
                             tp.release && !tp.enterBurst);
                    tp = DlsToneStep(kDlsTonePriority,
                                     kDlsToneEvExpired);
                    HS_CHECK(tp.tone == kDlsToneWail &&
                             tp.release && !tp.enterBurst);
                    // expiry at Wail is a no-op (no release —
                    // nothing was ever asserted); expiry at
                    // Wail 2 releases — a rest tone that
                    // still asserts a FAST loop
                    tp = DlsToneStep(kDlsToneWail,
                                     kDlsToneEvExpired);
                    HS_CHECK(tp.tone == kDlsToneWail &&
                             !tp.release && !tp.enterBurst);
                    tp = DlsToneStep(kDlsToneWail2,
                                     kDlsToneEvExpired);
                    HS_CHECK(tp.tone == kDlsToneWail &&
                             tp.release && !tp.enterBurst);
                    // resets, all bursts + both rests
                    tp = DlsToneStep(kDlsToneYelp, kDlsToneEvReset);
                    HS_CHECK(tp.tone == kDlsToneWail &&
                             tp.release && !tp.enterBurst);
                    tp = DlsToneStep(kDlsToneYelp2,
                                     kDlsToneEvReset);
                    HS_CHECK(tp.tone == kDlsToneWail &&
                             tp.release && !tp.enterBurst);
                    tp = DlsToneStep(kDlsTonePriority,
                                     kDlsToneEvReset);
                    HS_CHECK(tp.tone == kDlsToneWail &&
                             tp.release && !tp.enterBurst);
                    tp = DlsToneStep(kDlsToneWail, kDlsToneEvReset);
                    HS_CHECK(tp.tone == kDlsToneWail &&
                             !tp.release && !tp.enterBurst);
                    tp = DlsToneStep(kDlsToneWail2,
                                     kDlsToneEvReset);
                    HS_CHECK(tp.tone == kDlsToneWail &&
                             tp.release && !tp.enterBurst);
                    // persist across stage changes: an event
                    // that is not tap / expiry / reset never
                    // moves the selection, from any tone
                    tp = DlsToneStep(kDlsToneYelp, 99);
                    HS_CHECK(tp.tone == kDlsToneYelp &&
                             !tp.release && !tp.enterBurst);
                    tp = DlsToneStep(kDlsToneYelp2, 99);
                    HS_CHECK(tp.tone == kDlsToneYelp2 &&
                             !tp.release && !tp.enterBurst);
                    tp = DlsToneStep(kDlsTonePriority, -1);
                    HS_CHECK(tp.tone == kDlsTonePriority &&
                             !tp.release && !tp.enterBurst);
                    tp = DlsToneStep(kDlsToneWail2, 99);
                    HS_CHECK(tp.tone == kDlsToneWail2 &&
                             !tp.release && !tp.enterBurst);
                    tp = DlsToneStep(kDlsToneWail, 99);
                    HS_CHECK(tp.tone == kDlsToneWail &&
                             !tp.release && !tp.enterBurst);
                    // The horn-hold pick (2026-11-14, ladder
                    // corrected 2026-11-15): it agrees with
                    // the step's entry counters (Wail 2 / Yelp
                    // / Yelp 2 all 1, Priority 0), and Wail
                    // holds the stock FAST pick (1) — which IS
                    // the Wail 2 sound. The two tables move
                    // together, so the hold can never drift
                    // from the cycle. The release reset's Wail
                    // landing is the reset rows pinned above
                    // (all bursts + Wail 2 + at rest).
                    HS_CHECK(DlsToneCounterForTone(kDlsToneWail2) == 1 &&
                             DlsToneCounterForTone(kDlsToneYelp) == 1 &&
                             DlsToneCounterForTone(kDlsToneYelp2) == 1 &&
                             DlsToneCounterForTone(kDlsTonePriority) == 0 &&
                             DlsToneCounterForTone(kDlsToneWail) == 1 &&
                             DlsToneCounterForTone(kDlsToneWail2) ==
                                 DlsToneStep(kDlsToneWail,
                                             kDlsToneEvTap).counter &&
                             DlsToneCounterForTone(kDlsToneYelp) ==
                                 DlsToneStep(kDlsToneWail2,
                                             kDlsToneEvTap).counter &&
                             DlsToneCounterForTone(kDlsToneYelp2) ==
                                 DlsToneStep(kDlsToneYelp,
                                             kDlsToneEvTap).counter &&
                             DlsToneCounterForTone(kDlsTonePriority) ==
                                 DlsToneStep(kDlsToneYelp2,
                                             kDlsToneEvTap).counter);
                }
                HS_BATTERY("tone FAST-slot value (5-tone re-point)");
                // The 5-tone re-point's value table
                // (2026-11-15): Wail 2 restores the loaded
                // FAST value; Yelp / Yelp 2 copy the set's
                // own EXTRA1 / EXTRA2 values in; Wail and
                // Priority need no write at all (Wail is
                // released, Priority reads WARNING). The
                // values are the shell's resolved copies —
                // the pure function only routes them.
                {
                    const uint32_t orig = 0x11111111u;
                    const uint32_t e1 = 0x22222222u;
                    const uint32_t e2 = 0x33333333u;
                    HS_CHECK(DlsToneFastValue(kDlsToneWail2, orig, e1, e2) == orig &&
                             DlsToneFastValue(kDlsToneYelp, orig, e1, e2) == e1 &&
                             DlsToneFastValue(kDlsToneYelp2, orig, e1, e2) == e2 &&
                             DlsToneFastValue(kDlsToneWail, orig, e1, e2) == kDlsToneFastNoWrite &&
                             DlsToneFastValue(kDlsTonePriority, orig, e1, e2) == kDlsToneFastNoWrite &&
                             DlsToneFastValue(99, orig, e1, e2) == kDlsToneFastNoWrite);
                }
                HS_BATTERY("tone hold contrast (L3 hold-contrast pick)");
                // The L3 hold's contrast tone (2026-11-15):
                // Yelp, unless the selection is already a
                // yelp — then Priority. The hold always
                // sounds different from the selection, at
                // every tone; the hold tone's counter is the
                // step's own entry counter for that tone,
                // and its FAST-slot value is the re-point
                // table's value for that tone (EXTRA1 for
                // Yelp, no write for Priority). An
                // out-of-range selection holds Yelp. The
                // counter table itself is unchanged — the
                // hold passes its hold tone through it,
                // never the current selection.
                {
                    HS_CHECK(DlsToneHoldTone(kDlsToneWail) == kDlsToneYelp &&
                             DlsToneHoldTone(kDlsToneWail2) == kDlsToneYelp &&
                             DlsToneHoldTone(kDlsToneYelp) == kDlsTonePriority &&
                             DlsToneHoldTone(kDlsToneYelp2) == kDlsTonePriority &&
                             DlsToneHoldTone(kDlsTonePriority) == kDlsToneYelp &&
                             DlsToneHoldTone(99) == kDlsToneYelp);
                    // the hold tone's counter is the step's
                    // entry counter for the hold tone itself
                    HS_CHECK(DlsToneCounterForTone(DlsToneHoldTone(kDlsToneWail)) ==
                                 DlsToneStep(kDlsToneWail2, kDlsToneEvTap).counter &&
                             DlsToneCounterForTone(DlsToneHoldTone(kDlsToneWail2)) ==
                                 DlsToneStep(kDlsToneWail2, kDlsToneEvTap).counter &&
                             DlsToneCounterForTone(DlsToneHoldTone(kDlsToneYelp)) ==
                                 DlsToneStep(kDlsToneYelp2, kDlsToneEvTap).counter &&
                             DlsToneCounterForTone(DlsToneHoldTone(kDlsToneYelp2)) ==
                                 DlsToneStep(kDlsToneYelp2, kDlsToneEvTap).counter &&
                             DlsToneCounterForTone(DlsToneHoldTone(kDlsTonePriority)) ==
                                 DlsToneStep(kDlsToneWail2, kDlsToneEvTap).counter);
                    // the hold tone's slot value is the
                    // re-point table's value for it
                    const uint32_t orig = 0x11111111u;
                    const uint32_t e1 = 0x22222222u;
                    const uint32_t e2 = 0x33333333u;
                    HS_CHECK(DlsToneFastValue(DlsToneHoldTone(kDlsToneWail), orig, e1, e2) == e1 &&
                             DlsToneFastValue(DlsToneHoldTone(kDlsToneWail2), orig, e1, e2) == e1 &&
                             DlsToneFastValue(DlsToneHoldTone(kDlsToneYelp), orig, e1, e2) == kDlsToneFastNoWrite &&
                             DlsToneFastValue(DlsToneHoldTone(kDlsToneYelp2), orig, e1, e2) == kDlsToneFastNoWrite &&
                             DlsToneFastValue(DlsToneHoldTone(kDlsTonePriority), orig, e1, e2) == e1);
                }
                HS_BATTERY("tone hold arm delay (L3 hold arms at 500 ms)");
                // The L3 hold arm delay (2026-11-15, his
                // order): the hold arms only once the press
                // has lasted kDlsToneHoldArmMs (500 ms) —
                // the game's own vanilla tap window
                // (HistoryPressed(500)). A press released
                // before that is a pure vanilla tap and the
                // hold never arms; a press held past it arms
                // exactly once. The boundary is the game's
                // window, not an arbitrary number: 499 ms
                // never arms, 500 ms arms.
                {
                    HS_CHECK(kDlsToneHoldArmMs == 500);
                    HS_CHECK(!DlsToneHoldArmStep(0, false) &&
                             !DlsToneHoldArmStep(499, false) &&
                             DlsToneHoldArmStep(500, false) &&
                             DlsToneHoldArmStep(2000, false) &&
                             !DlsToneHoldArmStep(500, true) &&
                             !DlsToneHoldArmStep(2000, true));
                }
                HS_BATTERY("tone siren-off reset gate");
                // The siren-off / stand-down release gate
                // (2026-11-15, the double-honk): the
                // per-tick release fires only when the mod
                // owns live tone state and the horn is not
                // held. Idle state never releases (nothing
                // to release, and the game owns the horn);
                // a held horn never releases (the bit is
                // the game's live horn signal while held);
                // live state with the horn up releases
                // exactly once, on the transition.
                {
                    HS_CHECK(!DlsToneOffResetStep(false, false) &&
                             !DlsToneOffResetStep(false, true) &&
                             !DlsToneOffResetStep(true, true) &&
                             DlsToneOffResetStep(true, false));
                }
                HS_BATTERY("tone re-entry (state-observed wait)");
                // The re-entry fix's wait machine (2026-11-09):
                // a burst-to-burst entry is gated on the
                // machine being OBSERVED back at SLOW (state
                // 1) — any other state (FAST still up, OFF,
                // WARNING) keeps the wait; the 1000 ms cap
                // degrades to entering anyway rather than
                // hanging; observed SLOW beats the cap when
                // both land together; arming stores the
                // entry's counter + burst, a re-arm mid-wait
                // RETARGETS (newest counter/burst, the wait
                // itself continues), and a cancel (the step
                // to Wail) drops the gate for good.
                {
                    DlsToneReenter rw;
                    DlsToneReenterPlan rp;
                    // arm a burst-to-burst entry: gate on,
                    // counter + burst stored
                    rw = DlsToneReenterArm(rw, 0, 4000, true);
                    HS_CHECK(rw.waiting && rw.counter == 0 &&
                             rw.burstMs == 4000);
                    // arm a first entry: no gate
                    rw = DlsToneReenter();
                    rw = DlsToneReenterArm(rw, 1, 8000, false);
                    HS_CHECK(!rw.waiting && rw.counter == 1 &&
                             rw.burstMs == 8000);
                    // retarget mid-wait: newest counter/burst
                    // win, the wait continues
                    rw = DlsToneReenter();
                    rw = DlsToneReenterArm(rw, 1, 8000, true);
                    rw = DlsToneReenterArm(rw, 0, 4000, true);
                    HS_CHECK(rw.waiting && rw.counter == 0 &&
                             rw.burstMs == 4000);
                    // an arm that asks for no wait never
                    // clears a wait already in progress
                    rw = DlsToneReenterArm(rw, 1, 8000, false);
                    HS_CHECK(rw.waiting && rw.counter == 1 &&
                             rw.burstMs == 8000);
                    // FAST still up: the wait holds, early
                    // and just under the cap
                    rw = DlsToneReenter();
                    rw = DlsToneReenterArm(rw, 0, 4000, true);
                    rp = DlsToneReenterTick(rw, 2, 0);
                    HS_CHECK(!rp.enter && !rp.sawSlow &&
                             !rp.timeout);
                    rp = DlsToneReenterTick(rw, 2, 999);
                    HS_CHECK(!rp.enter && !rp.sawSlow &&
                             !rp.timeout);
                    // observed SLOW: enter, named as such
                    rp = DlsToneReenterTick(rw, 1, 0);
                    HS_CHECK(rp.enter && rp.sawSlow &&
                             !rp.timeout);
                    // observed SLOW past the cap: SLOW wins
                    rp = DlsToneReenterTick(rw, 1, 5000);
                    HS_CHECK(rp.enter && rp.sawSlow &&
                             !rp.timeout);
                    // never fell: the cap enters anyway,
                    // named as a timeout (state OFF here,
                    // WARNING below — neither is SLOW)
                    rp = DlsToneReenterTick(rw, 0, 1000);
                    HS_CHECK(rp.enter && !rp.sawSlow &&
                             rp.timeout);
                    rp = DlsToneReenterTick(rw, 3, 1000);
                    HS_CHECK(rp.enter && !rp.sawSlow &&
                             rp.timeout);
                    // OFF under the cap is still a wait
                    rp = DlsToneReenterTick(rw, 0, 500);
                    HS_CHECK(!rp.enter && !rp.sawSlow &&
                             !rp.timeout);
                    // cancel (step to Wail): the gate drops
                    // and even an observed SLOW enters nothing
                    rw = DlsToneReenterCancel(rw);
                    rp = DlsToneReenterTick(rw, 1, 0);
                    HS_CHECK(!rw.waiting && !rp.enter &&
                             !rp.sawSlow && !rp.timeout);
                    // no wait armed at all: no opinion,
                    // however the state and clock read
                    rw = DlsToneReenter();
                    rp = DlsToneReenterTick(rw, 1, 99999);
                    HS_CHECK(!rp.enter && !rp.sawSlow &&
                             !rp.timeout);
                }
                HS_BATTERY("tone muted tap (unmute at Wail)");
                // His request (2026-11-10): while the MANUAL
                // mute is on, a D-pad Down tap does not step
                // the tone — it unmutes, and the selection
                // resets to Wail, from any tone. Unmuted, the
                // decision has no opinion (unmute false, the
                // selection handed back untouched) and the
                // tap runs DlsToneStep's cycle row exactly as
                // before — the cycle itself is the tone step
                // battery's ground, not re-proven here.
                {
                    DlsMuteTapPlan mp;
                    // muted, from each selection: unmute,
                    // land on Wail (no cycle step happens —
                    // Wail is reached from Yelp directly,
                    // not via Priority)
                    mp = DlsMuteTapStep(true, kDlsToneWail);
                    HS_CHECK(mp.unmute &&
                             mp.tone == kDlsToneWail);
                    mp = DlsMuteTapStep(true, kDlsToneWail2);
                    HS_CHECK(mp.unmute &&
                             mp.tone == kDlsToneWail);
                    mp = DlsMuteTapStep(true, kDlsToneYelp);
                    HS_CHECK(mp.unmute &&
                             mp.tone == kDlsToneWail);
                    mp = DlsMuteTapStep(true, kDlsToneYelp2);
                    HS_CHECK(mp.unmute &&
                             mp.tone == kDlsToneWail);
                    mp = DlsMuteTapStep(true, kDlsTonePriority);
                    HS_CHECK(mp.unmute &&
                             mp.tone == kDlsToneWail);
                    // unmuted: no opinion from any selection
                    mp = DlsMuteTapStep(false, kDlsToneWail);
                    HS_CHECK(!mp.unmute &&
                             mp.tone == kDlsToneWail);
                    mp = DlsMuteTapStep(false, kDlsToneWail2);
                    HS_CHECK(!mp.unmute &&
                             mp.tone == kDlsToneWail2);
                    mp = DlsMuteTapStep(false, kDlsToneYelp);
                    HS_CHECK(!mp.unmute &&
                             mp.tone == kDlsToneYelp);
                    mp = DlsMuteTapStep(false, kDlsToneYelp2);
                    HS_CHECK(!mp.unmute &&
                             mp.tone == kDlsToneYelp2);
                    mp = DlsMuteTapStep(false, kDlsTonePriority);
                    HS_CHECK(!mp.unmute &&
                             mp.tone == kDlsTonePriority);
                }
                HS_BATTERY("tone mute gate (mute wins over bursts)");
                // His report (2026-11-16): on any tone other
                // than Wail, engaging the mute — the manual
                // hold-Down toggle OR cycling to a stage whose
                // config forces mute on — left the tone
                // sounding. Root cause (game source): the
                // mute lands only in the vehicle's muted flag,
                // which UpdateSiren's SLOW case honours and
                // its FAST case never reads — and every
                // non-Wail tone is a FAST/WARNING child the
                // tone tick holds up with its own horn-bit
                // assertion. The fix is a gate in the tone
                // tick: under the effective mute, any live
                // tone state cancels through the full release
                // and the selection lands on Wail. The two
                // pures are the whole decision: the resolution
                // (the stage pin governs over the manual
                // latent in BOTH directions — the tri-state
                // precedence) and the gate (cancel iff muted
                // AND live, live = selection not Wail, or
                // asserting, or pending).
                {
                    // the resolution's full truth table:
                    // unpinned, the latent is the mute
                    HS_CHECK(!DlsToneMutedEff(false, false, false) &&
                             DlsToneMutedEff(false, false, true) &&
                             !DlsToneMutedEff(false, true, false) &&
                             DlsToneMutedEff(false, true, true));
                    // pinned: the pin value is the mute,
                    // whichever way the latent stands — a
                    // forced-off pin unmutes under a live
                    // latent, a forced-on pin mutes under a
                    // dead one (stage-force rows)
                    HS_CHECK(!DlsToneMutedEff(true, false, false) &&
                             !DlsToneMutedEff(true, false, true) &&
                             DlsToneMutedEff(true, true, false) &&
                             DlsToneMutedEff(true, true, true));
                    DlsToneMutePlan gp;
                    // unmuted: no opinion over any state —
                    // the tick runs exactly as before
                    gp = DlsToneMuteStep(false, kDlsToneYelp,
                                         true, false);
                    HS_CHECK(!gp.cancel);
                    gp = DlsToneMuteStep(false, kDlsTonePriority,
                                         false, true);
                    HS_CHECK(!gp.cancel);
                    gp = DlsToneMuteStep(false, kDlsToneWail2,
                                         true, true);
                    HS_CHECK(!gp.cancel);
                    // muted at rest: nothing to silence —
                    // Wail standing, nothing asserting or
                    // pending, the gate stays out of the way
                    gp = DlsToneMuteStep(true, kDlsToneWail,
                                         false, false);
                    HS_CHECK(!gp.cancel);
                    // muted during each burst tone while it
                    // sounds (asserting): cancel — Yelp,
                    // Yelp 2 and Priority alike
                    gp = DlsToneMuteStep(true, kDlsToneYelp,
                                         true, false);
                    HS_CHECK(gp.cancel);
                    gp = DlsToneMuteStep(true, kDlsToneYelp2,
                                         true, false);
                    HS_CHECK(gp.cancel);
                    gp = DlsToneMuteStep(true, kDlsTonePriority,
                                         true, false);
                    HS_CHECK(gp.cancel);
                    // Wail 2, the deadline-free rest tone:
                    // its assertion is live state too, so the
                    // mute ends it instead of waiting on a
                    // deadline that does not exist
                    gp = DlsToneMuteStep(true, kDlsToneWail2,
                                         true, false);
                    HS_CHECK(gp.cancel);
                    // a burst in flight (pending — a tap's
                    // arm or a re-entry wait) cancels before
                    // it can ever enter, from any selection
                    gp = DlsToneMuteStep(true, kDlsToneYelp,
                                         false, true);
                    HS_CHECK(gp.cancel);
                    gp = DlsToneMuteStep(true, kDlsToneWail,
                                         false, true);
                    HS_CHECK(gp.cancel);
                    // a selection standing on a burst tone
                    // with neither flag set (the residue
                    // case) is live by the tone term alone
                    gp = DlsToneMuteStep(true, kDlsToneYelp2,
                                         false, false);
                    HS_CHECK(gp.cancel);
                    // the composition the shell performs:
                    // the cancel's release is DlsToneStep's
                    // reset row — from each burst tone it
                    // lands on Wail WITH a release, and a
                    // deadline reaching that Wail afterwards
                    // (the burst-end-while-muted case) is
                    // the step's no-op: silent Wail, no
                    // release owed, nothing re-enters
                    {
                        const int32_t bursts[3] = {
                            kDlsToneYelp, kDlsToneYelp2,
                            kDlsTonePriority};
                        for (int i = 0; i < 3; i++) {
                            const DlsTonePlan rp = DlsToneStep(
                                bursts[i], kDlsToneEvReset);
                            HS_CHECK(rp.tone == kDlsToneWail &&
                                     rp.release &&
                                     !rp.enterBurst);
                            const DlsTonePlan xp = DlsToneStep(
                                rp.tone, kDlsToneEvExpired);
                            HS_CHECK(xp.tone == kDlsToneWail &&
                                     !xp.release &&
                                     !xp.enterBurst);
                        }
                    }
                }
                HS_BATTERY("white-lamp full-record rule (§6.5)");
                // 2026-11-16 (the DLS white-lamp fix): the
                // §6.5 disposition — DlsColorRuleSkipsLamp, the
                // predicate DlsMemApplyMode's lamp loop is
                // built on — pinned over the whole embedded
                // corpus. A white lamp (stock colour FFFFFF in
                // the sig tables) is skipped whole, no word of
                // its record written, UNLESS a declared stage
                // authors its colour — when it takes the full
                // composed record like any other lamp. Before
                // the fix the authored case wrote the colour
                // word alone, leaving the lamp on its stock
                // flash pattern while its authored group ran
                // the config's (fbi/fbi2 Stage 1 rear lamp 11
                // amber but out of sync; hardware 2026-11-16).
                // The white masks below are the fleet census
                // over kDlsFleet's stock colours (the tables
                // build.sh's signature audit pins against the
                // masked sig rows the shipped test reads); the
                // fire masks are the authored-on-white lamp
                // sets counted over the authored XML — on the
                // current default set the widened write fires
                // ONLY for police3 Stage 1 lamps 10/11, fbi
                // and fbi2 Stage 1 lamp 11, and policet Stage
                // 1 lamp 4, and in no Stage 2. The legacy arm
                // pins the other half: with no declaration an
                // authored colour never widens — every white
                // lamp skips whole, exactly the shipped rule.
                {
                    static const struct {
                        const char* name;
                        int32_t setting;
                        uint32_t white;        // bit = light idx
                        uint32_t fire1, fire2; // authored-on-white
                    } kWhite[14] = {
                        {"police", 13, 0x00000000u, 0u, 0u},
                        {"sheriff", 13, 0x00000000u, 0u, 0u},
                        {"police2", 1, 0x00000000u, 0u, 0u},
                        {"police3", 2, 0x00000600u, 0x00000600u, 0u},
                        {"police4", 1, 0x00000000u, 0u, 0u},
                        {"fbi", 12, 0x00000600u, 0x00000400u, 0u},
                        {"fbi2", 12, 0x00000600u, 0x00000400u, 0u},
                        {"sheriff2", 1, 0x00000000u, 0u, 0u},
                        {"pranger", 1, 0x00000000u, 0u, 0u},
                        {"riot", 1, 0x00000000u, 0u, 0u},
                        {"policeold1", 5, 0x000FFF08u, 0u, 0u},
                        {"policeold2", 8, 0x000FFF00u, 0u, 0u},
                        {"policet", 5, 0x000FFF08u, 0x00000008u, 0u},
                        {"policeb", 6, 0x000FC000u, 0u, 0u},
                    };
                    for (int ci = 0; ci < 14; ++ci) {
                        DlsCfg cc;
                        const DlsFleetModel* fm =
                            DlsFleetFor(kWhite[ci].name);
                        if (fm) BuildEmbeddedDls(*fm, cc);
                        // the white census itself, read through
                        // the shipped test over the sig tables
                        uint32_t white = 0;
                        for (int32_t l = 0; l < 20; ++l)
                            if (DlsMemIsWhiteLamp(kWhite[ci].setting,
                                                  l))
                                white |= 1u << uint32_t(l);
                        HS_CHECK(cc.valid && cc.hasDecl &&
                                 white == kWhite[ci].white);
                        // declared arm, stages 1 and 2 (the
                        // stages that apply — Stage 3 is the
                        // stock stage and never reaches
                        // DlsMemApplyMode): the skip set is
                        // exactly the white lamps the stage does
                        // not author a colour for
                        for (int32_t st = 1; st <= 2; ++st) {
                            uint32_t skip = 0;
                            for (int32_t l = 0; l < 20; ++l)
                                if (DlsColorRuleSkipsLamp(
                                        kWhite[ci].setting,
                                        cc.stages[st], l, true))
                                    skip |= 1u << uint32_t(l);
                            const uint32_t fire =
                                st == 1 ? kWhite[ci].fire1
                                        : kWhite[ci].fire2;
                            HS_CHECK(skip ==
                                     (kWhite[ci].white & ~fire));
                        }
                        // legacy arm: no declaration, no
                        // widening — the skip set is the white
                        // set whole, on both authored stages
                        bool legacyOk = true;
                        for (int32_t st = 1; st <= 2 && legacyOk;
                             ++st)
                            for (int32_t l = 0; l < 20; ++l)
                                if (DlsColorRuleSkipsLamp(
                                        kWhite[ci].setting,
                                        cc.stages[st], l, false) !=
                                    DlsMemIsWhiteLamp(
                                        kWhite[ci].setting, l))
                                    legacyOk = false;
                        HS_CHECK(legacyOk);
                    }
                }
                HS_BATTERY("block pick (canonical cluster)");
                // 2026-11-16 (BLOCKPICK): DlsPickBlockIndex,
                // the arbitration DlsMemBlockFor runs over the
                // scan's recorded candidates. A cluster is a
                // pitch-consistency class (origin = block -
                // id * 0x5E8); preference: heap clusters first,
                // then most distinct ids, then earliest
                // recorded; within a cluster, order 0 first,
                // then any order, first recorded first. Pinned
                // below: the single-run shape (identical to
                // the standing rule), the convicted geometry
                // (a complete non-heap copy recorded before
                // the heap table — the heap table wins), the
                // standing tie (two complete heap runs — the
                // earliest wins; the documented limit of
                // §7.3's residual exposure), fragment
                // shadowing (a lone candidate recorded before
                // the complete run never wins), preference
                // fall-through (an id only a lesser cluster
                // carries still resolves there), and the
                // empty/absent cases.
                {
                    const uint64_t P = 0x5E8;  // kDmSettingBlockSize
                    const int32_t kFleet[9] = {1, 2, 4, 5, 6, 7,
                                               8, 12, 13};
                    uint64_t blocks[32];
                    int32_t ids[32], orders[32], heap[32];
                    int32_t n = 0;
                    // append one full run (9 blocks, fleet
                    // order) at a table origin
                    auto run = [&](uint64_t origin, int32_t hp) {
                        for (int s = 0; s < 9; ++s) {
                            blocks[n] = origin +
                                        uint64_t(kFleet[s]) * P;
                            ids[n] = kFleet[s];
                            orders[n] = 0;
                            heap[n] = hp;
                            ++n;
                        }
                    };
                    // single heap run: the standing rule
                    n = 0;
                    run(0x40000000ull, 1);
                    HS_CHECK(DlsPickBlockIndex(blocks, ids, orders,
                                               heap, n, 12) == 7);
                    HS_CHECK(DlsPickBlockIndex(blocks, ids, orders,
                                               heap, n, 1) == 0);
                    HS_CHECK(DlsPickBlockIndex(blocks, ids, orders,
                                               heap, n, 3) == -1);
                    // convicted geometry: complete non-heap copy
                    // recorded first, heap table second — the
                    // heap table's blocks win every id
                    n = 0;
                    run(0x50000000ull, 0);
                    run(0x60000000ull, 1);
                    HS_CHECK(DlsPickBlockIndex(blocks, ids, orders,
                                               heap, n, 12) == 16);
                    HS_CHECK(DlsPickBlockIndex(blocks, ids, orders,
                                               heap, n, 1) == 9);
                    // two complete heap runs: earliest wins
                    n = 0;
                    run(0x50000000ull, 1);
                    run(0x60000000ull, 1);
                    HS_CHECK(DlsPickBlockIndex(blocks, ids, orders,
                                               heap, n, 12) == 7);
                    // fragment shadowing: a lone order-0
                    // candidate for 12 recorded before the
                    // complete heap run never wins
                    n = 0;
                    blocks[n] = 0x70000000ull + 12 * P;
                    ids[n] = 12;
                    orders[n] = 0;
                    heap[n] = 1;
                    ++n;
                    run(0x60000000ull, 1);
                    HS_CHECK(DlsPickBlockIndex(blocks, ids, orders,
                                               heap, n, 12) == 8);
                    HS_CHECK(DlsPickBlockIndex(blocks, ids, orders,
                                               heap, n, 5) == 4);
                    // heap beats completeness; an id only the
                    // lesser cluster carries falls through to it
                    n = 0;
                    run(0x50000000ull, 0);  // 9 ids, non-heap
                    blocks[n] = 0x60000000ull + 1 * P;
                    ids[n] = 1;
                    orders[n] = 0;
                    heap[n] = 1;
                    ++n;
                    blocks[n] = 0x60000000ull + 2 * P;
                    ids[n] = 2;
                    orders[n] = 0;
                    heap[n] = 1;
                    ++n;
                    HS_CHECK(DlsPickBlockIndex(blocks, ids, orders,
                                               heap, n, 1) == 9);
                    HS_CHECK(DlsPickBlockIndex(blocks, ids, orders,
                                               heap, n, 12) == 7);
                    // within a cluster: order 0 beats an earlier
                    // order-1 record of the same block
                    n = 0;
                    blocks[n] = 0x60000000ull + 12 * P;
                    ids[n] = 12;
                    orders[n] = 1;
                    heap[n] = 1;
                    ++n;
                    blocks[n] = 0x60000000ull + 12 * P;
                    ids[n] = 12;
                    orders[n] = 0;
                    heap[n] = 1;
                    ++n;
                    HS_CHECK(DlsPickBlockIndex(blocks, ids, orders,
                                               heap, n, 12) == 1);
                    // empty list
                    HS_CHECK(DlsPickBlockIndex(blocks, ids, orders,
                                               heap, 0, 12) == -1);
                }
                HS_BATTERY("render binding (physical id resolution)");
                // 2026-11-16 (the index fix): DlsResolvePhysId,
                // the pure mapping DlsMemSync's applies are
                // keyed by — config (carcols) id + the stored
                // model-info index read -> the physical id
                // whose block the writes land in. Hardware
                // conviction (bind probe 495606bf): fbi2
                // stores index 1 under carcols id 12; sheriff2
                // (id 1) and police (id 13) store index == id.
                // Pinned below: the identity diagonal (every
                // fleet id under a truthful read resolves to
                // itself — the byte-identical-writes claim for
                // every car except fbi/fbi2 rests on this),
                // the convicted alias (12 under stored 1 -> 1,
                // and the pitch arithmetic that makes ids 1
                // and 12 the same physical block), the
                // fallback shapes (a refused read, a zero, an
                // out-of-table index all return the carcols id
                // untouched, so the apply is never blocked),
                // and the reverse direction (the mapping
                // follows the stored index, not the config).
                {
                    const uint64_t P = 0x5E8;  // kDmSettingBlockSize
                    const int32_t kFleet[9] = {1, 2, 4, 5, 6, 7,
                                               8, 12, 13};
                    const uint64_t kOrigin = 0x40000000ull;
                    // identity diagonal + distinctness: under
                    // truthful reads the nine physical ids are
                    // the nine config ids, on pairwise distinct
                    // blocks
                    for (int a = 0; a < 9; ++a) {
                        HS_CHECK(DlsResolvePhysId(kFleet[a],
                                                  kFleet[a]) ==
                                 kFleet[a]);
                        for (int b = a + 1; b < 9; ++b)
                            HS_CHECK(
                                kOrigin +
                                        uint64_t(DlsResolvePhysId(
                                            kFleet[a], kFleet[a])) *
                                            P !=
                                    kOrigin +
                                        uint64_t(DlsResolvePhysId(
                                            kFleet[b], kFleet[b])) *
                                            P);
                    }
                    // the convicted alias: fbi/fbi2 (config
                    // 12, stored 1) resolve to physical 1 —
                    // the same block sheriff2's own applies
                    // (config 1, stored 1) resolve to
                    HS_CHECK(DlsResolvePhysId(12, 1) == 1);
                    HS_CHECK(kOrigin +
                                 uint64_t(DlsResolvePhysId(12, 1)) *
                                     P ==
                             kOrigin +
                                 uint64_t(DlsResolvePhysId(1, 1)) *
                                     P);
                    // fallback: the carcols id rules — a
                    // refused read (-1), the no-siren zero, an
                    // index outside the verifiable table (3 is
                    // a real m_Sirens entry, fbiold, but
                    // carries no signature the §6 gate could
                    // verify), and an out-of-range byte
                    HS_CHECK(DlsResolvePhysId(12, -1) == 12);
                    HS_CHECK(DlsResolvePhysId(12, 0) == 12);
                    HS_CHECK(DlsResolvePhysId(12, 3) == 12);
                    HS_CHECK(DlsResolvePhysId(12, 200) == 12);
                    HS_CHECK(DlsResolvePhysId(1, -1) == 1);
                    HS_CHECK(DlsResolvePhysId(13, -1) == 13);
                    // the mapping follows the stored index,
                    // not the config: a car storing 12 under
                    // config 1 would resolve to physical 12
                    HS_CHECK(DlsResolvePhysId(1, 12) == 12);
                }
