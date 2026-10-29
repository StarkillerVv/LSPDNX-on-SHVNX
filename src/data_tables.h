// Single-definition tables (inline) - see docs/TABLES.md.
#pragma once
// Agency + station tables extracted mechanically from the LSPDFR 0.4.9
// decompilation XML (agency.xml / stations.xml) - verified 2026-10-16.

struct AgencyDef { const char* script; const char* name; };
inline const AgencyDef kAgencies[16] = {
    {"lspd", "Los Santos Police Department"},
    {"lssd", "Los Santos County Sheriff"},
    {"sahp", "San Andreas Highway Patrol"},
    {"nysp", "North Yankton State Patrol"},
    {"lspd_swat", "Los Santos Police Department SWAT"},
    {"lssd_swat", "Los Santos County Sheriff SWAT"},
    {"noose", "National Office of Security Enforcement"},
    {"lspd_asu", "LSPD Air Support Unit"},
    {"noose_asu", "NOOSE Air Support Unit"},
    {"lsfd", "Los Santos Fire Department (EMS)"},
    {"lsfd_fire", "Los Santos Fire Department (Fire)"},
    {"fib", "Federal Investigation Bureau"},
    {"iaa", "International Affairs Agency"},
    {"doa", "Drug Observation Agency"},
    {"saspa", "San Andreas State Prison Authority"},
    {"sapr", "San Andreas Park Rangers"},
};

struct StationDef {
    const char* script; const char* name; int agency;
    float x, y, z, heading;
    float dropX, dropY, dropZ;
    float garageX, garageY, garageZ;
    float spawnX, spawnY, spawnZ, spawnHeading;
};
inline const StationDef kStations[11] = {
    {"vinewoodPol", "Vinewood Police Station", 0, 638.50, 1.75, 82.80, 70.00, 535.22, -28.05, 70.89, 528.27, -26.19, 70.63, 534.70, -26.82, 70.24, 210.00},
    {"laMesaPol", "La Mesa Police Station", 0, 826.80, -1290.00, 28.24, 270.00, 0.0f, 0.0f, 0.0f, 871.06, -1350.21, 26.31, 859.69, -1342.59, 25.64, 90.00},
    {"rockfordPol", "Rockford Hills Police Station", 0, -561.65, -131.65, 38.21, 20.00, 0.0f, 0.0f, 0.0f, -571.29, -143.53, 37.08, -575.24, -150.06, 37.53, 202.00},
    {"vespucciPol", "Vespucci Police Station", 0, -1108.18, -845.18, 19.32, 305.00, 0.0f, 0.0f, 0.0f, -1123.17, -838.12, 13.37, -1123.95, -845.03, 13.04, 128.00},
    {"downtownInterior", "Downtown Police Station", 0, 450.07, -993.06, 30.00, 320.00, 477.00, -1023.00, 28.10, 434.07, -1014.01, 28.75, 435.76, -1017.74, 28.48, 90.00},
    {"davisSheriff", "Davis Sheriff Station", 1, 360.97, -1584.70, 29.29, 230.00, 0.0f, 0.0f, 0.0f, 378.42, -1629.53, 28.44, 384.53, -1622.42, 28.90, 320.00},
    {"sandySheriff", "Sandy Shores Sheriff Station", 1, 1848.73, 3689.98, 34.27, 28.00, 1851.00, 3711.92, 33.17, 0.0f, 0.0f, 0.0f, 1854.31, 3675.40, 33.33, 210.00},
    {"paletoSheriff", "Paleto Bay Sheriff Station", 1, -448.22, 6008.23, 31.72, 135.00, -452.70, 5998.00, 31.40, 0.0f, 0.0f, 0.0f, -438.52, 6028.82, 30.95, 31.00},
    {"beaverRanger", "Beaver Bush Ranger Station", 15, 379.31, 792.06, 190.41, 0.00, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.00},
    {"lsxAirport", "Los Santos Intl. Airport Field Office", 6, -864.61, -2408.92, 14.03, 60.00, -864.73, -2363.62, 13.43, -887.74, -2373.45, 14.02, -897.26, -2384.01, 13.55, 148.00},
    {"prison", "Bolingbroke Penitentiary", 14, 1846.49, 2585.95, 45.67, 90.00, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.00},
};
