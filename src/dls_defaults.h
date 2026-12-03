// LSPDNX — the embedded DLS default configs (Phase 4 migration,
// 2026-11-07): the fourteen staged files from
// docs/new-dls-defaults-2026-11-07/, embedded VERBATIM — the
// string contents are byte-identical to the staged files
// (verified by the generator script; the boot self-test parses
// every one through ParseDlsText). One embedded default per
// car; a per-car dls-<model>.xml in the settings folder
// replaces it when present. ambulance and firetruk have NO
// embedded config by StarkillerVv's pick — plain stock.
// 2026-11-14 refresh: the lamp-map line's final set
// (siren-lamp-map/ported/) — fbi/fbi2 rear-lamp colour fixes,
// Stage 1 white-lamp authoring, LED colours on the config
// stages; every Stage 3 block byte-identical to the previous
// defaults (stock untouched).
#pragma once
#include <cstddef>

struct DlsDefaultText {
    const char* name;
    const char* text;
    size_t len;
};

static const char kDlsDefault_police[] =
    R"XML(<?xml version="1.0" encoding="UTF-8"?>
<!-- DLSv2 VEHICLE CONFIGURATION FILE - exported by SirenEditor (Switch siren editor) from siren setting 13 "police dual lightbar"; new format: the <Stages> declaration fixes the stage count and the Stock stage; a Stock stage's mode carries behaviour only (mute=/yield=/pullover=) with its light content dormant; colours ride color="RRGGBB" on the items of the stage that authors them -->
<Model vehicles="police">
	<Info name="police.xml"/>
	<Stages>
		<Stage index="1"/>
		<Stage index="2"/>
		<Stage index="3" stock="1"/>
	</Stages>
	<Modes>
		<Mode name="Stage 1" mute="1" steadyon="0" steady="1,6" brightness="110" breathe="0">
			<Sequences>
				<Item id="1" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="2" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="3" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="4" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="5" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="6" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="7" sequence="00000000000000000000000000000000"/>
				<Item id="8" sequence="00000000000000000000000000000000"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="12" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="13" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="14" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="15" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="16" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="17" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="18" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="19" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="20" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 2" steadyon="1" steady="1,6,7,8,11,14,15,20" brightness="110">
			<Sequences>
				<Item id="1" sequence="11111111111111111111111111111111" color="FF0300"/>
				<Item id="2" sequence="11001100110011001100110011001100"/>
				<Item id="3" sequence="11001100110011001100110011001100"/>
				<Item id="4" sequence="00110011001100110011001100110011"/>
				<Item id="5" sequence="00110011001100110011001100110011"/>
				<Item id="6" sequence="11111111111111111111111111111111"/>
				<Item id="7" sequence="11111111111111111111111111111111"/>
				<Item id="8" sequence="11111111111111111111111111111111"/>
				<Item id="9" sequence="11001100110011001100110011001100"/>
				<Item id="10" sequence="00110011001100110011001100110011"/>
				<Item id="11" sequence="11111111111111111111111111111111"/>
				<Item id="12" sequence="11001100110011001100110011001100"/>
				<Item id="13" sequence="00110011001100110011001100110011"/>
				<Item id="14" sequence="11111111111111111111111111111111"/>
				<Item id="15" sequence="11111111111111111111111111111111"/>
				<Item id="16" sequence="11001100110011001100110011001100"/>
				<Item id="17" sequence="11001100110011001100110011001100"/>
				<Item id="18" sequence="00110011001100110011001100110011"/>
				<Item id="19" sequence="00110011001100110011001100110011"/>
				<Item id="20" sequence="11111111111111111111111111111111"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 3" stock="1">
			<Sequences>
				<Item id="1" sequence="01010101010101010101010101010101"/>
				<Item id="2" sequence="10101010101011010101010100101010"/>
				<Item id="3" sequence="01010101010101010101010100101011"/>
				<Item id="4" sequence="10101010101010101010101010110101"/>
				<Item id="5" sequence="01010101010110101010101001010101"/>
				<Item id="6" sequence="10101010101010101010101010101010"/>
				<Item id="7" sequence="01010101010101010101010101010101"/>
				<Item id="8" sequence="10101010101010101010101010101010"/>
				<Item id="9" sequence="10101010101010101010101010101010"/>
				<Item id="10" sequence="01010101010101010101010101010101"/>
				<Item id="11" sequence="01010101010101010111110101010101"/>
				<Item id="12" sequence="10101010101010101010101010101010"/>
				<Item id="13" sequence="10101010101010101010101010101010"/>
				<Item id="14" sequence="01010101010101010101010101010101"/>
				<Item id="15" sequence="11111111111111111111111111111111"/>
				<Item id="16" sequence="11111111111111111111111111111111"/>
				<Item id="17" sequence="11111111111111111111111111111111"/>
				<Item id="18" sequence="11111111111111111111111111111111"/>
				<Item id="19" sequence="11111111111111111111111111111111"/>
				<Item id="20" sequence="11111111111111111111111111111111"/>
			</Sequences>
		</Mode>
	</Modes>
	<ControlGroups>
		<ControlGroup name="Stages" cycle="CYCLE_STAGES" rev_cycle="REVERSE_CYCLE_STAGES" toggle="TOGGLE_STAGES">
			<Modes>
				<Mode>Stage 1</Mode>
				<Mode>Stage 2</Mode>
				<Mode>Stage 3</Mode>
			</Modes>
		</ControlGroup>
	</ControlGroups>
</Model>
)XML";

static const char kDlsDefault_police2[] =
    R"XML(<?xml version="1.0" encoding="UTF-8"?>
<!-- DLSv2 VEHICLE CONFIGURATION FILE - ported by Muse from StarkillerVv's SirenEditor Stanier config (siren setting 13 "police dual lightbar") via the YFT bone map: group-first, rank-by-x translation (STANIER-PORT-TRANSLATION.md). Absent lamps and protected white ids carry zero items; lamps with no Stanier analogue are zero-filled pending his ruling (see PORT-REPORT.md) -->
<Model vehicles="police2">
	<Info name="police2.xml"/>
	<Stages>
		<Stage index="1"/>
		<Stage index="2"/>
		<Stage index="3" stock="1"/>
	</Stages>
	<Modes>
		<Mode name="Stage 1" mute="1" steadyon="0" steady="1,6" brightness="110" breathe="0">
			<Sequences>
				<Item id="1" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="2" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="3" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="4" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="5" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="6" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="7" sequence="00000000000000000000000000000000"/>
				<Item id="8" sequence="00000000000000000000000000000000"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="12" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="13" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="14" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 2" steadyon="1" steady="1,6,7,8,11,14" brightness="110">
			<Sequences>
				<Item id="1" sequence="11111111111111111111111111111111"/>
				<Item id="2" sequence="11001100110011001100110011001100"/>
				<Item id="3" sequence="11001100110011001100110011001100"/>
				<Item id="4" sequence="00110011001100110011001100110011"/>
				<Item id="5" sequence="00110011001100110011001100110011"/>
				<Item id="6" sequence="11111111111111111111111111111111"/>
				<Item id="7" sequence="11111111111111111111111111111111"/>
				<Item id="8" sequence="11111111111111111111111111111111"/>
				<Item id="9" sequence="11001100110011001100110011001100"/>
				<Item id="10" sequence="00110011001100110011001100110011"/>
				<Item id="11" sequence="11111111111111111111111111111111"/>
				<Item id="12" sequence="11001100110011001100110011001100"/>
				<Item id="13" sequence="00110011001100110011001100110011"/>
				<Item id="14" sequence="11111111111111111111111111111111" color="000AFF"/>
				<Item id="15" sequence="11001100110011001100110011001100"/>
				<Item id="16" sequence="00110011001100110011001100110011"/>
				<Item id="17" sequence="11001100110011001100110011001100"/>
				<Item id="18" sequence="00110011001100110011001100110011"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 3" stock="1">
			<Sequences>
				<Item id="1" sequence="01010101010101010101010101010101"/>
				<Item id="2" sequence="10101010101011010101010100101010"/>
				<Item id="3" sequence="01010101010101010101010100101011"/>
				<Item id="4" sequence="10101010101010101010101010110101"/>
				<Item id="5" sequence="01010101010110101010101001010101"/>
				<Item id="6" sequence="10101010101010101010101010101010"/>
				<Item id="7" sequence="01010101010101010101010101010101"/>
				<Item id="8" sequence="10101010101010101010101010101010"/>
				<Item id="9" sequence="10101010101010101010101010101010"/>
				<Item id="10" sequence="01010101010101010101010101010101"/>
				<Item id="11" sequence="01010101010101010111110101010101"/>
				<Item id="12" sequence="10101010101010101010101010101010"/>
				<Item id="13" sequence="10101010101010101010101010101010"/>
				<Item id="14" sequence="01010101010101010101010101010101"/>
				<Item id="15" sequence="10101010101010101010101010101010"/>
				<Item id="16" sequence="01010101010101010101010101010101"/>
				<Item id="17" sequence="10101010101010101010101010101010"/>
				<Item id="18" sequence="01010101010101010101010101010101"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
	</Modes>
	<ControlGroups>
		<ControlGroup name="Stages" cycle="CYCLE_STAGES" rev_cycle="REVERSE_CYCLE_STAGES" toggle="TOGGLE_STAGES">
			<Modes>
				<Mode>Stage 1</Mode>
				<Mode>Stage 2</Mode>
				<Mode>Stage 3</Mode>
			</Modes>
		</ControlGroup>
	</ControlGroups>
</Model>
)XML";

static const char kDlsDefault_police3[] =
    R"XML(<?xml version="1.0" encoding="UTF-8"?>
<!-- DLSv2 VEHICLE CONFIGURATION FILE - ported by Muse from StarkillerVv's SirenEditor Stanier config (siren setting 13 "police dual lightbar") via the YFT bone map: group-first, rank-by-x translation (STANIER-PORT-TRANSLATION.md). Absent lamps and protected white ids carry zero items; lamps with no Stanier analogue are zero-filled pending his ruling (see PORT-REPORT.md) -->
<Model vehicles="police3">
	<Info name="police3.xml"/>
	<Stages>
		<Stage index="1"/>
		<Stage index="2"/>
		<Stage index="3" stock="1"/>
	</Stages>
	<Modes>
		<Mode name="Stage 1" mute="1" steadyon="0" steady="1,4" brightness="110" breathe="0">
			<Sequences>
				<Item id="1" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="2" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="3" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="4" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="5" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="6" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="7" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="8" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="9" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="10" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="11" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="12" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="13" sequence="00000000000000000000000000000000"/>
				<Item id="14" sequence="00000000000000000000000000000000"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 2" steadyon="1" steady="1,4,5,8,9,12,13,14" brightness="110">
			<Sequences>
				<Item id="1" sequence="11111111111111111111111111111111"/>
				<Item id="2" sequence="11001100110011001100110011001100"/>
				<Item id="3" sequence="00110011001100110011001100110011"/>
				<Item id="4" sequence="11111111111111111111111111111111"/>
				<Item id="5" sequence="11111111111111111111111111111111"/>
				<Item id="6" sequence="11001100110011001100110011001100"/>
				<Item id="7" sequence="00110011001100110011001100110011"/>
				<Item id="8" sequence="11111111111111111111111111111111"/>
				<Item id="9" sequence="11111111111111111111111111111111"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="00000000000000000000000000000000"/>
				<Item id="12" sequence="11111111111111111111111111111111" color="000AFF"/>
				<Item id="13" sequence="11111111111111111111111111111111"/>
				<Item id="14" sequence="11111111111111111111111111111111" color="000AFF"/>
				<Item id="15" sequence="11001100110011001100110011001100"/>
				<Item id="16" sequence="00110011001100110011001100110011"/>
				<Item id="17" sequence="11001100110011001100110011001100"/>
				<Item id="18" sequence="11001100110011001100110011001100"/>
				<Item id="19" sequence="00110011001100110011001100110011"/>
				<Item id="20" sequence="00110011001100110011001100110011"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 3" stock="1">
			<Sequences>
				<Item id="1" sequence="01010101010101010101010101010101"/>
				<Item id="2" sequence="01010101010101010101010100101011"/>
				<Item id="3" sequence="10101010101010101010101010110101"/>
				<Item id="4" sequence="10101010101010101010101010101010"/>
				<Item id="5" sequence="01010101010101010111110101010101"/>
				<Item id="6" sequence="10101010101010101010101010101010"/>
				<Item id="7" sequence="10101010101010101010101010101010"/>
				<Item id="8" sequence="01010101010101010101010101010101"/>
				<Item id="9" sequence="01010101010101010111110101010101"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="00000000000000000000000000000000"/>
				<Item id="12" sequence="01010101010101010101010101010101"/>
				<Item id="13" sequence="01010101010101010101010101010101"/>
				<Item id="14" sequence="10101010101010101010101010101010"/>
				<Item id="15" sequence="10101010101010101010101010101010"/>
				<Item id="16" sequence="01010101010101010101010101010101"/>
				<Item id="17" sequence="10101010101010101010101010101010"/>
				<Item id="18" sequence="10101010101010101010101010101010"/>
				<Item id="19" sequence="01010101010101010101010101010101"/>
				<Item id="20" sequence="01010101010101010101010101010101"/>
			</Sequences>
		</Mode>
	</Modes>
	<ControlGroups>
		<ControlGroup name="Stages" cycle="CYCLE_STAGES" rev_cycle="REVERSE_CYCLE_STAGES" toggle="TOGGLE_STAGES">
			<Modes>
				<Mode>Stage 1</Mode>
				<Mode>Stage 2</Mode>
				<Mode>Stage 3</Mode>
			</Modes>
		</ControlGroup>
	</ControlGroups>
</Model>
)XML";

static const char kDlsDefault_police4[] =
    R"XML(<?xml version="1.0" encoding="UTF-8"?>
<!-- DLSv2 VEHICLE CONFIGURATION FILE - ported by Muse from StarkillerVv's SirenEditor Stanier config (siren setting 13 "police dual lightbar") via the YFT bone map: group-first, rank-by-x translation (STANIER-PORT-TRANSLATION.md). Absent lamps and protected white ids carry zero items; lamps with no Stanier analogue are zero-filled pending his ruling (see PORT-REPORT.md) -->
<Model vehicles="police4">
	<Info name="police4.xml"/>
	<Stages>
		<Stage index="1"/>
		<Stage index="2"/>
		<Stage index="3" stock="1"/>
	</Stages>
	<Modes>
		<Mode name="Stage 1" mute="1" steadyon="0" steady="17,18" brightness="110" breathe="0">
			<Sequences>
				<Item id="1" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="2" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="3" sequence="00000000000000000000000000000000"/>
				<Item id="4" sequence="00000000000000000000000000000000"/>
				<Item id="5" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="6" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="7" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="8" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="12" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="13" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="14" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="15" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="16" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="17" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="18" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 2" steadyon="1" steady="12,14,17,18" brightness="110">
			<Sequences>
				<Item id="1" sequence="11001100110011001100110011001100"/>
				<Item id="2" sequence="11001100110011001100110011001100"/>
				<Item id="3" sequence="00000000000000000000000000000000"/>
				<Item id="4" sequence="00000000000000000000000000000000"/>
				<Item id="5" sequence="00110011001100110011001100110011"/>
				<Item id="6" sequence="00110011001100110011001100110011"/>
				<Item id="7" sequence="11001100110011001100110011001100"/>
				<Item id="8" sequence="00110011001100110011001100110011"/>
				<Item id="9" sequence="11001100110011001100110011001100"/>
				<Item id="10" sequence="00110011001100110011001100110011"/>
				<Item id="11" sequence="11001100110011001100110011001100"/>
				<Item id="12" sequence="11111111111111111111111111111111"/>
				<Item id="13" sequence="00110011001100110011001100110011"/>
				<Item id="14" sequence="11111111111111111111111111111111" color="000AFF"/>
				<Item id="15" sequence="11001100110011001100110011001100"/>
				<Item id="16" sequence="00110011001100110011001100110011"/>
				<Item id="17" sequence="11111111111111111111111111111111"/>
				<Item id="18" sequence="11111111111111111111111111111111"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 3" stock="1">
			<Sequences>
				<Item id="1" sequence="10101010101011010101010100101010"/>
				<Item id="2" sequence="10101010101011010101010100101010"/>
				<Item id="3" sequence="00000000000000000000000000000000"/>
				<Item id="4" sequence="00000000000000000000000000000000"/>
				<Item id="5" sequence="01010101010110101010101001010101"/>
				<Item id="6" sequence="01010101010110101010101001010101"/>
				<Item id="7" sequence="01010101010101010101010100101011"/>
				<Item id="8" sequence="10101010101010101010101010110101"/>
				<Item id="9" sequence="10101010101010101010101010101010"/>
				<Item id="10" sequence="01010101010101010101010101010101"/>
				<Item id="11" sequence="10101010101010101010101010101010"/>
				<Item id="12" sequence="01010101010101010111110101010101"/>
				<Item id="13" sequence="10101010101010101010101010101010"/>
				<Item id="14" sequence="01010101010101010101010101010101"/>
				<Item id="15" sequence="10101010101010101010101010101010"/>
				<Item id="16" sequence="10101010101010101010101010101010"/>
				<Item id="17" sequence="01010101010101010101010101010101"/>
				<Item id="18" sequence="10101010101010101010101010101010"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
	</Modes>
	<ControlGroups>
		<ControlGroup name="Stages" cycle="CYCLE_STAGES" rev_cycle="REVERSE_CYCLE_STAGES" toggle="TOGGLE_STAGES">
			<Modes>
				<Mode>Stage 1</Mode>
				<Mode>Stage 2</Mode>
				<Mode>Stage 3</Mode>
			</Modes>
		</ControlGroup>
	</ControlGroups>
</Model>
)XML";

static const char kDlsDefault_fbi[] =
    R"XML(<?xml version="1.0" encoding="UTF-8"?>
<!-- DLSv2 VEHICLE CONFIGURATION FILE - ported by Muse from StarkillerVv's SirenEditor Stanier config (siren setting 13 "police dual lightbar") via the YFT bone map: group-first, rank-by-x translation (STANIER-PORT-TRANSLATION.md). Absent lamps and protected white ids carry zero items; lamps with no Stanier analogue are zero-filled pending his ruling (see PORT-REPORT.md) -->
<Model vehicles="fbi">
	<Info name="fbi.xml"/>
	<Stages>
		<Stage index="1"/>
		<Stage index="2"/>
		<Stage index="3" stock="1"/>
	</Stages>
	<Modes>
		<Mode name="Stage 1" mute="1" steadyon="0" steady="1,6,17,18" brightness="110" breathe="0">
			<Sequences>
				<Item id="1" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="2" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="3" sequence="00000000000000000000000000000000"/>
				<Item id="4" sequence="00000000000000000000000000000000"/>
				<Item id="5" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="6" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="7" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="8" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="12" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="13" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="14" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="15" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="16" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="17" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="18" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 2" steadyon="1" steady="1,6,12,14,17,18" brightness="110">
			<Sequences>
				<Item id="1" sequence="11111111111111111111111111111111"/>
				<Item id="2" sequence="11001100110011001100110011001100"/>
				<Item id="3" sequence="00000000000000000000000000000000"/>
				<Item id="4" sequence="00000000000000000000000000000000"/>
				<Item id="5" sequence="00110011001100110011001100110011"/>
				<Item id="6" sequence="11111111111111111111111111111111"/>
				<Item id="7" sequence="11001100110011001100110011001100"/>
				<Item id="8" sequence="00110011001100110011001100110011"/>
				<Item id="9" sequence="11001100110011001100110011001100"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="00000000000000000000000000000000"/>
				<Item id="12" sequence="11111111111111111111111111111111"/>
				<Item id="13" sequence="00110011001100110011001100110011" color="000AFF"/>
				<Item id="14" sequence="11111111111111111111111111111111"/>
				<Item id="15" sequence="11001100110011001100110011001100" color="FF0300"/>
				<Item id="16" sequence="00110011001100110011001100110011"/>
				<Item id="17" sequence="11111111111111111111111111111111"/>
				<Item id="18" sequence="11111111111111111111111111111111"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 3" stock="1">
			<Sequences>
				<Item id="1" sequence="01010101010101010101010101010101"/>
				<Item id="2" sequence="10101010101011010101010100101010"/>
				<Item id="3" sequence="00000000000000000000000000000000"/>
				<Item id="4" sequence="00000000000000000000000000000000"/>
				<Item id="5" sequence="01010101010110101010101001010101"/>
				<Item id="6" sequence="10101010101010101010101010101010"/>
				<Item id="7" sequence="01010101010101010101010100101011"/>
				<Item id="8" sequence="10101010101010101010101010110101"/>
				<Item id="9" sequence="10101010101010101010101010101010"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="00000000000000000000000000000000"/>
				<Item id="12" sequence="01010101010101010111110101010101"/>
				<Item id="13" sequence="10101010101010101010101010101010"/>
				<Item id="14" sequence="01010101010101010101010101010101"/>
				<Item id="15" sequence="10101010101010101010101010101010"/>
				<Item id="16" sequence="10101010101010101010101010101010"/>
				<Item id="17" sequence="01010101010101010101010101010101"/>
				<Item id="18" sequence="10101010101010101010101010101010"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
	</Modes>
	<ControlGroups>
		<ControlGroup name="Stages" cycle="CYCLE_STAGES" rev_cycle="REVERSE_CYCLE_STAGES" toggle="TOGGLE_STAGES">
			<Modes>
				<Mode>Stage 1</Mode>
				<Mode>Stage 2</Mode>
				<Mode>Stage 3</Mode>
			</Modes>
		</ControlGroup>
	</ControlGroups>
</Model>
)XML";

static const char kDlsDefault_fbi2[] =
    R"XML(<?xml version="1.0" encoding="UTF-8"?>
<!-- DLSv2 VEHICLE CONFIGURATION FILE - ported by Muse from StarkillerVv's SirenEditor Stanier config (siren setting 13 "police dual lightbar") via the YFT bone map: group-first, rank-by-x translation (STANIER-PORT-TRANSLATION.md). Absent lamps and protected white ids carry zero items; lamps with no Stanier analogue are zero-filled pending his ruling (see PORT-REPORT.md) -->
<Model vehicles="fbi2">
	<Info name="fbi2.xml"/>
	<Stages>
		<Stage index="1"/>
		<Stage index="2"/>
		<Stage index="3" stock="1"/>
	</Stages>
	<Modes>
		<Mode name="Stage 1" mute="1" steadyon="0" steady="1,6,17,18" brightness="110" breathe="0">
			<Sequences>
				<Item id="1" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="2" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="3" sequence="00000000000000000000000000000000"/>
				<Item id="4" sequence="00000000000000000000000000000000"/>
				<Item id="5" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="6" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="7" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="8" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="12" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="13" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="14" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="18" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 2" steadyon="1" steady="1,6,12,14,17,18" brightness="110">
			<Sequences>
				<Item id="1" sequence="11111111111111111111111111111111"/>
				<Item id="2" sequence="11001100110011001100110011001100"/>
				<Item id="3" sequence="00000000000000000000000000000000"/>
				<Item id="4" sequence="00000000000000000000000000000000"/>
				<Item id="5" sequence="00110011001100110011001100110011"/>
				<Item id="6" sequence="11111111111111111111111111111111"/>
				<Item id="7" sequence="11001100110011001100110011001100"/>
				<Item id="8" sequence="00110011001100110011001100110011"/>
				<Item id="9" sequence="11001100110011001100110011001100"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="00000000000000000000000000000000"/>
				<Item id="12" sequence="11111111111111111111111111111111"/>
				<Item id="13" sequence="00110011001100110011001100110011" color="000AFF"/>
				<Item id="14" sequence="11111111111111111111111111111111"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="11111111111111111111111111111111"/>
				<Item id="18" sequence="11111111111111111111111111111111"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 3" stock="1">
			<Sequences>
				<Item id="1" sequence="01010101010101010101010101010101"/>
				<Item id="2" sequence="10101010101011010101010100101010"/>
				<Item id="3" sequence="00000000000000000000000000000000"/>
				<Item id="4" sequence="00000000000000000000000000000000"/>
				<Item id="5" sequence="01010101010110101010101001010101"/>
				<Item id="6" sequence="10101010101010101010101010101010"/>
				<Item id="7" sequence="01010101010101010101010100101011"/>
				<Item id="8" sequence="10101010101010101010101010110101"/>
				<Item id="9" sequence="10101010101010101010101010101010"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="00000000000000000000000000000000"/>
				<Item id="12" sequence="01010101010101010111110101010101"/>
				<Item id="13" sequence="10101010101010101010101010101010"/>
				<Item id="14" sequence="01010101010101010101010101010101"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="01010101010101010101010101010101"/>
				<Item id="18" sequence="10101010101010101010101010101010"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
	</Modes>
	<ControlGroups>
		<ControlGroup name="Stages" cycle="CYCLE_STAGES" rev_cycle="REVERSE_CYCLE_STAGES" toggle="TOGGLE_STAGES">
			<Modes>
				<Mode>Stage 1</Mode>
				<Mode>Stage 2</Mode>
				<Mode>Stage 3</Mode>
			</Modes>
		</ControlGroup>
	</ControlGroups>
</Model>
)XML";

static const char kDlsDefault_sheriff[] =
    R"XML(<?xml version="1.0" encoding="UTF-8"?>
<!-- DLSv2 VEHICLE CONFIGURATION FILE - ported by Muse from StarkillerVv's SirenEditor Stanier config (siren setting 13 "police dual lightbar") via the YFT bone map: group-first, rank-by-x translation (STANIER-PORT-TRANSLATION.md). Absent lamps and protected white ids carry zero items; lamps with no Stanier analogue are zero-filled pending his ruling (see PORT-REPORT.md) -->
<Model vehicles="sheriff">
	<Info name="sheriff.xml"/>
	<Stages>
		<Stage index="1"/>
		<Stage index="2"/>
		<Stage index="3" stock="1"/>
	</Stages>
	<Modes>
		<Mode name="Stage 1" mute="1" steadyon="0" steady="1,6" brightness="110" breathe="0">
			<Sequences>
				<Item id="1" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="2" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="3" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="4" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="5" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="6" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="7" sequence="00000000000000000000000000000000"/>
				<Item id="8" sequence="00000000000000000000000000000000"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="12" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="13" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="14" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="15" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="16" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="17" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="18" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="19" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="20" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 2" steadyon="1" steady="1,6,11,14,15,20" brightness="110">
			<Sequences>
				<Item id="1" sequence="11111111111111111111111111111111" color="FF0300"/>
				<Item id="2" sequence="11001100110011001100110011001100"/>
				<Item id="3" sequence="11001100110011001100110011001100"/>
				<Item id="4" sequence="00110011001100110011001100110011"/>
				<Item id="5" sequence="00110011001100110011001100110011"/>
				<Item id="6" sequence="11111111111111111111111111111111"/>
				<Item id="7" sequence="00000000000000000000000000000000"/>
				<Item id="8" sequence="00000000000000000000000000000000"/>
				<Item id="9" sequence="11001100110011001100110011001100"/>
				<Item id="10" sequence="00110011001100110011001100110011"/>
				<Item id="11" sequence="11111111111111111111111111111111"/>
				<Item id="12" sequence="11001100110011001100110011001100"/>
				<Item id="13" sequence="00110011001100110011001100110011"/>
				<Item id="14" sequence="11111111111111111111111111111111"/>
				<Item id="15" sequence="11111111111111111111111111111111"/>
				<Item id="16" sequence="11001100110011001100110011001100"/>
				<Item id="17" sequence="11001100110011001100110011001100"/>
				<Item id="18" sequence="00110011001100110011001100110011"/>
				<Item id="19" sequence="00110011001100110011001100110011"/>
				<Item id="20" sequence="11111111111111111111111111111111"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 3" stock="1">
			<Sequences>
				<Item id="1" sequence="01010101010101010101010101010101"/>
				<Item id="2" sequence="10101010101011010101010100101010"/>
				<Item id="3" sequence="01010101010101010101010100101011"/>
				<Item id="4" sequence="10101010101010101010101010110101"/>
				<Item id="5" sequence="01010101010110101010101001010101"/>
				<Item id="6" sequence="10101010101010101010101010101010"/>
				<Item id="7" sequence="00000000000000000000000000000000"/>
				<Item id="8" sequence="00000000000000000000000000000000"/>
				<Item id="9" sequence="10101010101010101010101010101010"/>
				<Item id="10" sequence="01010101010101010101010101010101"/>
				<Item id="11" sequence="01010101010101010111110101010101"/>
				<Item id="12" sequence="10101010101010101010101010101010"/>
				<Item id="13" sequence="10101010101010101010101010101010"/>
				<Item id="14" sequence="01010101010101010101010101010101"/>
				<Item id="15" sequence="11111111111111111111111111111111"/>
				<Item id="16" sequence="11111111111111111111111111111111"/>
				<Item id="17" sequence="11111111111111111111111111111111"/>
				<Item id="18" sequence="11111111111111111111111111111111"/>
				<Item id="19" sequence="11111111111111111111111111111111"/>
				<Item id="20" sequence="11111111111111111111111111111111"/>
			</Sequences>
		</Mode>
	</Modes>
	<ControlGroups>
		<ControlGroup name="Stages" cycle="CYCLE_STAGES" rev_cycle="REVERSE_CYCLE_STAGES" toggle="TOGGLE_STAGES">
			<Modes>
				<Mode>Stage 1</Mode>
				<Mode>Stage 2</Mode>
				<Mode>Stage 3</Mode>
			</Modes>
		</ControlGroup>
	</ControlGroups>
</Model>
)XML";

static const char kDlsDefault_sheriff2[] =
    R"XML(<?xml version="1.0" encoding="UTF-8"?>
<!-- DLSv2 VEHICLE CONFIGURATION FILE - ported by Muse from StarkillerVv's SirenEditor Stanier config (siren setting 13 "police dual lightbar") via the YFT bone map: group-first, rank-by-x translation (STANIER-PORT-TRANSLATION.md). Absent lamps and protected white ids carry zero items; lamps with no Stanier analogue are zero-filled pending his ruling (see PORT-REPORT.md) -->
<Model vehicles="sheriff2">
	<Info name="sheriff2.xml"/>
	<Stages>
		<Stage index="1"/>
		<Stage index="2"/>
		<Stage index="3" stock="1"/>
	</Stages>
	<Modes>
		<Mode name="Stage 1" mute="1" steadyon="0" steady="1,6" brightness="110" breathe="0">
			<Sequences>
				<Item id="1" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="2" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="3" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="4" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="5" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="6" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="7" sequence="00000000000000000000000000000000"/>
				<Item id="8" sequence="00000000000000000000000000000000"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="12" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="13" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="14" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 2" steadyon="1" steady="1,6,9,10,11,14" brightness="110">
			<Sequences>
				<Item id="1" sequence="11111111111111111111111111111111"/>
				<Item id="2" sequence="11001100110011001100110011001100"/>
				<Item id="3" sequence="11001100110011001100110011001100"/>
				<Item id="4" sequence="00110011001100110011001100110011"/>
				<Item id="5" sequence="00110011001100110011001100110011"/>
				<Item id="6" sequence="11111111111111111111111111111111"/>
				<Item id="7" sequence="11001100110011001100110011001100"/>
				<Item id="8" sequence="00110011001100110011001100110011"/>
				<Item id="9" sequence="11111111111111111111111111111111"/>
				<Item id="10" sequence="11111111111111111111111111111111"/>
				<Item id="11" sequence="11111111111111111111111111111111"/>
				<Item id="12" sequence="11001100110011001100110011001100"/>
				<Item id="13" sequence="00110011001100110011001100110011"/>
				<Item id="14" sequence="11111111111111111111111111111111" color="000AFF"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 3" stock="1">
			<Sequences>
				<Item id="1" sequence="01010101010101010101010101010101"/>
				<Item id="2" sequence="10101010101011010101010100101010"/>
				<Item id="3" sequence="01010101010101010101010100101011"/>
				<Item id="4" sequence="10101010101010101010101010110101"/>
				<Item id="5" sequence="01010101010110101010101001010101"/>
				<Item id="6" sequence="10101010101010101010101010101010"/>
				<Item id="7" sequence="10101010101010101010101010101010"/>
				<Item id="8" sequence="01010101010101010101010101010101"/>
				<Item id="9" sequence="01010101010101010101010101010101"/>
				<Item id="10" sequence="10101010101010101010101010101010"/>
				<Item id="11" sequence="01010101010101010111110101010101"/>
				<Item id="12" sequence="10101010101010101010101010101010"/>
				<Item id="13" sequence="10101010101010101010101010101010"/>
				<Item id="14" sequence="01010101010101010101010101010101"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
	</Modes>
	<ControlGroups>
		<ControlGroup name="Stages" cycle="CYCLE_STAGES" rev_cycle="REVERSE_CYCLE_STAGES" toggle="TOGGLE_STAGES">
			<Modes>
				<Mode>Stage 1</Mode>
				<Mode>Stage 2</Mode>
				<Mode>Stage 3</Mode>
			</Modes>
		</ControlGroup>
	</ControlGroups>
</Model>
)XML";

static const char kDlsDefault_pranger[] =
    R"XML(<?xml version="1.0" encoding="UTF-8"?>
<!-- DLSv2 VEHICLE CONFIGURATION FILE - ported by Muse from StarkillerVv's SirenEditor Stanier config (siren setting 13 "police dual lightbar") via the YFT bone map: group-first, rank-by-x translation (STANIER-PORT-TRANSLATION.md). Absent lamps and protected white ids carry zero items; lamps with no Stanier analogue are zero-filled pending his ruling (see PORT-REPORT.md) -->
<Model vehicles="pranger">
	<Info name="pranger.xml"/>
	<Stages>
		<Stage index="1"/>
		<Stage index="2"/>
		<Stage index="3" stock="1"/>
	</Stages>
	<Modes>
		<Mode name="Stage 1" mute="1" steadyon="0" steady="1,6" brightness="110" breathe="0">
			<Sequences>
				<Item id="1" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="2" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="3" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="4" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="5" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="6" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="7" sequence="00000000000000000000000000000000"/>
				<Item id="8" sequence="00000000000000000000000000000000"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="12" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="13" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="14" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 2" steadyon="1" steady="1,6,9,10,11,14" brightness="110">
			<Sequences>
				<Item id="1" sequence="11111111111111111111111111111111"/>
				<Item id="2" sequence="11001100110011001100110011001100"/>
				<Item id="3" sequence="11001100110011001100110011001100"/>
				<Item id="4" sequence="00110011001100110011001100110011"/>
				<Item id="5" sequence="00110011001100110011001100110011"/>
				<Item id="6" sequence="11111111111111111111111111111111"/>
				<Item id="7" sequence="11001100110011001100110011001100"/>
				<Item id="8" sequence="00110011001100110011001100110011"/>
				<Item id="9" sequence="11111111111111111111111111111111"/>
				<Item id="10" sequence="11111111111111111111111111111111"/>
				<Item id="11" sequence="11111111111111111111111111111111"/>
				<Item id="12" sequence="11001100110011001100110011001100"/>
				<Item id="13" sequence="00110011001100110011001100110011"/>
				<Item id="14" sequence="11111111111111111111111111111111" color="000AFF"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 3" stock="1">
			<Sequences>
				<Item id="1" sequence="01010101010101010101010101010101"/>
				<Item id="2" sequence="10101010101011010101010100101010"/>
				<Item id="3" sequence="01010101010101010101010100101011"/>
				<Item id="4" sequence="10101010101010101010101010110101"/>
				<Item id="5" sequence="01010101010110101010101001010101"/>
				<Item id="6" sequence="10101010101010101010101010101010"/>
				<Item id="7" sequence="10101010101010101010101010101010"/>
				<Item id="8" sequence="01010101010101010101010101010101"/>
				<Item id="9" sequence="01010101010101010101010101010101"/>
				<Item id="10" sequence="10101010101010101010101010101010"/>
				<Item id="11" sequence="01010101010101010111110101010101"/>
				<Item id="12" sequence="10101010101010101010101010101010"/>
				<Item id="13" sequence="10101010101010101010101010101010"/>
				<Item id="14" sequence="01010101010101010101010101010101"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
	</Modes>
	<ControlGroups>
		<ControlGroup name="Stages" cycle="CYCLE_STAGES" rev_cycle="REVERSE_CYCLE_STAGES" toggle="TOGGLE_STAGES">
			<Modes>
				<Mode>Stage 1</Mode>
				<Mode>Stage 2</Mode>
				<Mode>Stage 3</Mode>
			</Modes>
		</ControlGroup>
	</ControlGroups>
</Model>
)XML";

static const char kDlsDefault_riot[] =
    R"XML(<?xml version="1.0" encoding="UTF-8"?>
<!-- DLSv2 VEHICLE CONFIGURATION FILE - ported by Muse from StarkillerVv's SirenEditor Stanier config (siren setting 13 "police dual lightbar") via the YFT bone map: group-first, rank-by-x translation (STANIER-PORT-TRANSLATION.md). Absent lamps and protected white ids carry zero items; lamps with no Stanier analogue are zero-filled pending his ruling (see PORT-REPORT.md) -->
<Model vehicles="riot">
	<Info name="riot.xml"/>
	<Stages>
		<Stage index="1"/>
		<Stage index="2"/>
		<Stage index="3" stock="1"/>
	</Stages>
	<Modes>
		<Mode name="Stage 1" mute="1" steadyon="0" steady="1,6" brightness="110" breathe="0">
			<Sequences>
				<Item id="1" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="2" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="3" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="4" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="5" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="6" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="7" sequence="00000000000000000000000000000000"/>
				<Item id="8" sequence="00000000000000000000000000000000"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="12" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="13" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="14" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 2" steadyon="1" steady="1,6,11,14" brightness="110">
			<Sequences>
				<Item id="1" sequence="11111111111111111111111111111111"/>
				<Item id="2" sequence="11001100110011001100110011001100"/>
				<Item id="3" sequence="11001100110011001100110011001100"/>
				<Item id="4" sequence="00110011001100110011001100110011"/>
				<Item id="5" sequence="00110011001100110011001100110011"/>
				<Item id="6" sequence="11111111111111111111111111111111"/>
				<Item id="7" sequence="11001100110011001100110011001100"/>
				<Item id="8" sequence="00110011001100110011001100110011"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="11111111111111111111111111111111"/>
				<Item id="12" sequence="11001100110011001100110011001100"/>
				<Item id="13" sequence="00110011001100110011001100110011"/>
				<Item id="14" sequence="11111111111111111111111111111111" color="000AFF"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 3" stock="1">
			<Sequences>
				<Item id="1" sequence="01010101010101010101010101010101"/>
				<Item id="2" sequence="10101010101011010101010100101010"/>
				<Item id="3" sequence="01010101010101010101010100101011"/>
				<Item id="4" sequence="10101010101010101010101010110101"/>
				<Item id="5" sequence="01010101010110101010101001010101"/>
				<Item id="6" sequence="10101010101010101010101010101010"/>
				<Item id="7" sequence="10101010101010101010101010101010"/>
				<Item id="8" sequence="01010101010101010101010101010101"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="01010101010101010111110101010101"/>
				<Item id="12" sequence="10101010101010101010101010101010"/>
				<Item id="13" sequence="10101010101010101010101010101010"/>
				<Item id="14" sequence="01010101010101010101010101010101"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
	</Modes>
	<ControlGroups>
		<ControlGroup name="Stages" cycle="CYCLE_STAGES" rev_cycle="REVERSE_CYCLE_STAGES" toggle="TOGGLE_STAGES">
			<Modes>
				<Mode>Stage 1</Mode>
				<Mode>Stage 2</Mode>
				<Mode>Stage 3</Mode>
			</Modes>
		</ControlGroup>
	</ControlGroups>
</Model>
)XML";

static const char kDlsDefault_policeold1[] =
    R"XML(<?xml version="1.0" encoding="UTF-8"?>
<!-- DLSv2 VEHICLE CONFIGURATION FILE - ported by Muse from StarkillerVv's SirenEditor Stanier config (siren setting 13 "police dual lightbar") via the YFT bone map: group-first, rank-by-x translation (STANIER-PORT-TRANSLATION.md). Absent lamps and protected white ids carry zero items; lamps with no Stanier analogue are zero-filled pending his ruling (see PORT-REPORT.md) -->
<Model vehicles="policeold1">
	<Info name="policeold1.xml"/>
	<Stages>
		<Stage index="1"/>
		<Stage index="2"/>
		<Stage index="3" stock="1"/>
	</Stages>
	<Modes>
		<Mode name="Stage 1" mute="1" steadyon="0" steady="1,7" brightness="110" breathe="0">
			<Sequences>
				<Item id="1" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="2" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="3" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="4" sequence="00000000000000000000000000000000"/>
				<Item id="5" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="6" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="7" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="8" sequence="00000000000000000000000000000000"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="00000000000000000000000000000000"/>
				<Item id="12" sequence="00000000000000000000000000000000"/>
				<Item id="13" sequence="00000000000000000000000000000000"/>
				<Item id="14" sequence="00000000000000000000000000000000"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 2" steadyon="1" steady="1,7" brightness="110">
			<Sequences>
				<Item id="1" sequence="11111111111111111111111111111111" color="FF0300"/>
				<Item id="2" sequence="11001100110011001100110011001100" color="FF0300"/>
				<Item id="3" sequence="11001100110011001100110011001100" color="FF0300"/>
				<Item id="4" sequence="00000000000000000000000000000000"/>
				<Item id="5" sequence="00110011001100110011001100110011" color="000AFF"/>
				<Item id="6" sequence="00110011001100110011001100110011" color="000AFF"/>
				<Item id="7" sequence="11111111111111111111111111111111" color="000AFF"/>
				<Item id="8" sequence="00000000000000000000000000000000"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="00000000000000000000000000000000"/>
				<Item id="12" sequence="00000000000000000000000000000000"/>
				<Item id="13" sequence="00000000000000000000000000000000"/>
				<Item id="14" sequence="00000000000000000000000000000000"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 3" stock="1">
			<Sequences>
				<Item id="1" sequence="01010101010101010101010101010101"/>
				<Item id="2" sequence="10101010101011010101010100101010"/>
				<Item id="3" sequence="01010101010101010101010100101011"/>
				<Item id="4" sequence="00000000000000000000000000000000"/>
				<Item id="5" sequence="10101010101010101010101010110101"/>
				<Item id="6" sequence="01010101010110101010101001010101"/>
				<Item id="7" sequence="10101010101010101010101010101010"/>
				<Item id="8" sequence="00000000000000000000000000000000"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="00000000000000000000000000000000"/>
				<Item id="12" sequence="00000000000000000000000000000000"/>
				<Item id="13" sequence="00000000000000000000000000000000"/>
				<Item id="14" sequence="00000000000000000000000000000000"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
	</Modes>
	<ControlGroups>
		<ControlGroup name="Stages" cycle="CYCLE_STAGES" rev_cycle="REVERSE_CYCLE_STAGES" toggle="TOGGLE_STAGES">
			<Modes>
				<Mode>Stage 1</Mode>
				<Mode>Stage 2</Mode>
				<Mode>Stage 3</Mode>
			</Modes>
		</ControlGroup>
	</ControlGroups>
</Model>
)XML";

static const char kDlsDefault_policeold2[] =
    R"XML(<?xml version="1.0" encoding="UTF-8"?>
<!-- DLSv2 VEHICLE CONFIGURATION FILE - ported by Muse from StarkillerVv's SirenEditor Stanier config (siren setting 13 "police dual lightbar") via the YFT bone map: group-first, rank-by-x translation (STANIER-PORT-TRANSLATION.md). Absent lamps and protected white ids carry zero items; lamps with no Stanier analogue are zero-filled pending his ruling (see PORT-REPORT.md) -->
<Model vehicles="policeold2">
	<Info name="policeold2.xml"/>
	<Stages>
		<Stage index="1"/>
		<Stage index="2"/>
		<Stage index="3" stock="1"/>
	</Stages>
	<Modes>
		<Mode name="Stage 1" mute="1" steadyon="0" steady="1,2" brightness="110" breathe="0">
			<Sequences>
				<Item id="1" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="2" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="3" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="4" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="5" sequence="00000000000000000000000000000000"/>
				<Item id="6" sequence="00000000000000000000000000000000"/>
				<Item id="7" sequence="00000000000000000000000000000000"/>
				<Item id="8" sequence="00000000000000000000000000000000"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="00000000000000000000000000000000"/>
				<Item id="12" sequence="00000000000000000000000000000000"/>
				<Item id="13" sequence="00000000000000000000000000000000"/>
				<Item id="14" sequence="00000000000000000000000000000000"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 2" steadyon="1" steady="1,2" brightness="110">
			<Sequences>
				<Item id="1" sequence="11111111111111111111111111111111" color="FF0300"/>
				<Item id="2" sequence="11111111111111111111111111111111" color="000AFF"/>
				<Item id="3" sequence="00110011001100110011001100110011" color="000AFF"/>
				<Item id="4" sequence="11001100110011001100110011001100" color="FF0300"/>
				<Item id="5" sequence="00000000000000000000000000000000"/>
				<Item id="6" sequence="00000000000000000000000000000000"/>
				<Item id="7" sequence="00000000000000000000000000000000"/>
				<Item id="8" sequence="00000000000000000000000000000000"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="00000000000000000000000000000000"/>
				<Item id="12" sequence="00000000000000000000000000000000"/>
				<Item id="13" sequence="00000000000000000000000000000000"/>
				<Item id="14" sequence="00000000000000000000000000000000"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 3" stock="1">
			<Sequences>
				<Item id="1" sequence="01010101010101010101010101010101"/>
				<Item id="2" sequence="10101010101010101010101010101010"/>
				<Item id="3" sequence="10101010101010101010101010110101"/>
				<Item id="4" sequence="01010101010101010101010100101011"/>
				<Item id="5" sequence="00000000000000000000000000000000"/>
				<Item id="6" sequence="00000000000000000000000000000000"/>
				<Item id="7" sequence="00000000000000000000000000000000"/>
				<Item id="8" sequence="00000000000000000000000000000000"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="00000000000000000000000000000000"/>
				<Item id="12" sequence="00000000000000000000000000000000"/>
				<Item id="13" sequence="00000000000000000000000000000000"/>
				<Item id="14" sequence="00000000000000000000000000000000"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
	</Modes>
	<ControlGroups>
		<ControlGroup name="Stages" cycle="CYCLE_STAGES" rev_cycle="REVERSE_CYCLE_STAGES" toggle="TOGGLE_STAGES">
			<Modes>
				<Mode>Stage 1</Mode>
				<Mode>Stage 2</Mode>
				<Mode>Stage 3</Mode>
			</Modes>
		</ControlGroup>
	</ControlGroups>
</Model>
)XML";

static const char kDlsDefault_policet[] =
    R"XML(<?xml version="1.0" encoding="UTF-8"?>
<!-- DLSv2 VEHICLE CONFIGURATION FILE - ported by Muse from StarkillerVv's SirenEditor Stanier config (siren setting 13 "police dual lightbar") via the YFT bone map: group-first, rank-by-x translation (STANIER-PORT-TRANSLATION.md). Absent lamps and protected white ids carry zero items; lamps with no Stanier analogue are zero-filled pending his ruling (see PORT-REPORT.md) -->
<Model vehicles="policet">
	<Info name="policet.xml"/>
	<Stages>
		<Stage index="1"/>
		<Stage index="2"/>
		<Stage index="3" stock="1"/>
	</Stages>
	<Modes>
		<Mode name="Stage 1" mute="1" steadyon="0" steady="1,7" brightness="110" breathe="0">
			<Sequences>
				<Item id="1" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="2" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="3" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="4" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="5" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="6" sequence="01010101010101010101010101010101" phase="3.14" color="FF4800"/>
				<Item id="7" sequence="10101010101010101010101010101010" phase="3.14" color="FF4800"/>
				<Item id="8" sequence="00000000000000000000000000000000"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="00000000000000000000000000000000"/>
				<Item id="12" sequence="00000000000000000000000000000000"/>
				<Item id="13" sequence="00000000000000000000000000000000"/>
				<Item id="14" sequence="00000000000000000000000000000000"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 2" steadyon="1" steady="1,7" brightness="110">
			<Sequences>
				<Item id="1" sequence="11111111111111111111111111111111" color="FF0300"/>
				<Item id="2" sequence="11001100110011001100110011001100" color="FF0300"/>
				<Item id="3" sequence="11001100110011001100110011001100" color="FF0300"/>
				<Item id="4" sequence="00000000000000000000000000000000"/>
				<Item id="5" sequence="00110011001100110011001100110011" color="000AFF"/>
				<Item id="6" sequence="00110011001100110011001100110011" color="000AFF"/>
				<Item id="7" sequence="11111111111111111111111111111111" color="000AFF"/>
				<Item id="8" sequence="00000000000000000000000000000000"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="00000000000000000000000000000000"/>
				<Item id="12" sequence="00000000000000000000000000000000"/>
				<Item id="13" sequence="00000000000000000000000000000000"/>
				<Item id="14" sequence="00000000000000000000000000000000"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 3" stock="1">
			<Sequences>
				<Item id="1" sequence="01010101010101010101010101010101"/>
				<Item id="2" sequence="10101010101011010101010100101010"/>
				<Item id="3" sequence="01010101010101010101010100101011"/>
				<Item id="4" sequence="01010101010101010101010100101011"/>
				<Item id="5" sequence="10101010101010101010101010110101"/>
				<Item id="6" sequence="01010101010110101010101001010101"/>
				<Item id="7" sequence="10101010101010101010101010101010"/>
				<Item id="8" sequence="00000000000000000000000000000000"/>
				<Item id="9" sequence="00000000000000000000000000000000"/>
				<Item id="10" sequence="00000000000000000000000000000000"/>
				<Item id="11" sequence="00000000000000000000000000000000"/>
				<Item id="12" sequence="00000000000000000000000000000000"/>
				<Item id="13" sequence="00000000000000000000000000000000"/>
				<Item id="14" sequence="00000000000000000000000000000000"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
	</Modes>
	<ControlGroups>
		<ControlGroup name="Stages" cycle="CYCLE_STAGES" rev_cycle="REVERSE_CYCLE_STAGES" toggle="TOGGLE_STAGES">
			<Modes>
				<Mode>Stage 1</Mode>
				<Mode>Stage 2</Mode>
				<Mode>Stage 3</Mode>
			</Modes>
		</ControlGroup>
	</ControlGroups>
</Model>
)XML";

static const char kDlsDefault_policeb[] =
    R"XML(<?xml version="1.0" encoding="UTF-8"?>
<!-- DLSv2 VEHICLE CONFIGURATION FILE - hand-adapted by Muse from StarkillerVv's SirenEditor Stanier config (siren setting 13) for policeb (setting 6, police bike), off the YFT bone map: the rear cluster (ids 1-10) carries the Stanier rear groups' behaviour, the upper fork pair (11/12) the dash role, the lower fork pair (13/14) the grille role. Lamps 15-20 have no bones on this model and carry zero items -->
<Model vehicles="policeb">
	<Info name="policeb.xml"/>
	<Stages>
		<Stage index="1"/>
		<Stage index="2"/>
		<Stage index="3" stock="1"/>
	</Stages>
	<Modes>
		<Mode name="Stage 1" mute="1" steadyon="0" steady="3,4" brightness="110" breathe="0">
			<Sequences>
				<Item id="1" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="2" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="3" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="4" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="5" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="6" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="7" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="8" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="9" sequence="01010101010101010101010101010101" color="FF4800"/>
				<Item id="10" sequence="10101010101010101010101010101010" color="FF4800"/>
				<Item id="11" sequence="00000000000000000000000000000000"/>
				<Item id="12" sequence="00000000000000000000000000000000"/>
				<Item id="13" sequence="00000000000000000000000000000000"/>
				<Item id="14" sequence="00000000000000000000000000000000"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 2" steadyon="1" steady="3,4,11,12" brightness="110">
			<Sequences>
				<Item id="1" sequence="11001100110011001100110011001100"/>
				<Item id="2" sequence="00110011001100110011001100110011"/>
				<Item id="3" sequence="11111111111111111111111111111111"/>
				<Item id="4" sequence="11111111111111111111111111111111"/>
				<Item id="5" sequence="11001100110011001100110011001100"/>
				<Item id="6" sequence="00110011001100110011001100110011"/>
				<Item id="7" sequence="11001100110011001100110011001100"/>
				<Item id="8" sequence="11001100110011001100110011001100"/>
				<Item id="9" sequence="00110011001100110011001100110011"/>
				<Item id="10" sequence="00110011001100110011001100110011"/>
				<Item id="11" sequence="11111111111111111111111111111111"/>
				<Item id="12" sequence="11111111111111111111111111111111"/>
				<Item id="13" sequence="11001100110011001100110011001100"/>
				<Item id="14" sequence="00110011001100110011001100110011"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
				<Item id="leftHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightHeadLight" sequence="00000000000000000000000000000000"/>
				<Item id="leftTailLight" sequence="00000000000000000000000000000000"/>
				<Item id="rightTailLight" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
		<Mode name="Stage 3" stock="1">
			<Sequences>
				<Item id="1" sequence="11111111111111111111111111111111"/>
				<Item id="2" sequence="11111111111111111111111111111111"/>
				<Item id="3" sequence="01010101010101010111110101010101"/>
				<Item id="4" sequence="11111111111111111111111111111111"/>
				<Item id="5" sequence="10101010101010101010101010101010"/>
				<Item id="6" sequence="11111111111111111111111111111111"/>
				<Item id="7" sequence="10101010101010101010101010101010"/>
				<Item id="8" sequence="01010101010101010101010101010101"/>
				<Item id="9" sequence="11111111111111111111111111111111"/>
				<Item id="10" sequence="11111111111111111111111111111111"/>
				<Item id="11" sequence="01010101010101010101010101010101"/>
				<Item id="12" sequence="10101010101010101010101010101010"/>
				<Item id="13" sequence="10101010101010101010101010101010"/>
				<Item id="14" sequence="01010101010101010101010101010101"/>
				<Item id="15" sequence="00000000000000000000000000000000"/>
				<Item id="16" sequence="00000000000000000000000000000000"/>
				<Item id="17" sequence="00000000000000000000000000000000"/>
				<Item id="18" sequence="00000000000000000000000000000000"/>
				<Item id="19" sequence="00000000000000000000000000000000"/>
				<Item id="20" sequence="00000000000000000000000000000000"/>
			</Sequences>
		</Mode>
	</Modes>
	<ControlGroups>
		<ControlGroup name="Stages" cycle="CYCLE_STAGES" rev_cycle="REVERSE_CYCLE_STAGES" toggle="TOGGLE_STAGES">
			<Modes>
				<Mode>Stage 1</Mode>
				<Mode>Stage 2</Mode>
				<Mode>Stage 3</Mode>
			</Modes>
		</ControlGroup>
	</ControlGroups>
</Model>
)XML";

static const DlsDefaultText kDlsDefaults[] = {
    {"police", kDlsDefault_police, sizeof(kDlsDefault_police) - 1},
    {"police2", kDlsDefault_police2, sizeof(kDlsDefault_police2) - 1},
    {"police3", kDlsDefault_police3, sizeof(kDlsDefault_police3) - 1},
    {"police4", kDlsDefault_police4, sizeof(kDlsDefault_police4) - 1},
    {"fbi", kDlsDefault_fbi, sizeof(kDlsDefault_fbi) - 1},
    {"fbi2", kDlsDefault_fbi2, sizeof(kDlsDefault_fbi2) - 1},
    {"sheriff", kDlsDefault_sheriff, sizeof(kDlsDefault_sheriff) - 1},
    {"sheriff2", kDlsDefault_sheriff2, sizeof(kDlsDefault_sheriff2) - 1},
    {"pranger", kDlsDefault_pranger, sizeof(kDlsDefault_pranger) - 1},
    {"riot", kDlsDefault_riot, sizeof(kDlsDefault_riot) - 1},
    {"policeold1", kDlsDefault_policeold1, sizeof(kDlsDefault_policeold1) - 1},
    {"policeold2", kDlsDefault_policeold2, sizeof(kDlsDefault_policeold2) - 1},
    {"policet", kDlsDefault_policet, sizeof(kDlsDefault_policet) - 1},
    {"policeb", kDlsDefault_policeb, sizeof(kDlsDefault_policeb) - 1},
};
static constexpr int32_t kDlsDefaultCount =
    int32_t(sizeof(kDlsDefaults) / sizeof(kDlsDefaults[0]));
