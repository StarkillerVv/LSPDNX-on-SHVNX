// LSPDNX — Ped interaction menus: target-agnostic contacts,
// ContactTick, and the ped pages (Stop The Ped / Ped Info / Tests).
// Split unit (docs/MAIN-CPP-SPLIT-PLAN.md): code moved by pure
// code motion from pullover.cpp (ped-menu sections).
#include "core.h"
#include "dls.h"
#include "menu.h"
#include "pullover.h"
#include "doorlock.h"
#include "custody.h"
#include "duty.h"
#include "compulite_tables.h"

// ----- Target-agnostic contacts (the doctrine, 2026-10-19) -------------------
// StarkillerVv, generalizing the Vehicle page's decoupling
// (section 20 addendum) the same evening: "(1) STOP THE PED
// works on ANY ped — walk up to any pedestrian and the ped
// interaction menu opens on THAT ped. (2) TRAFFIC STOP works
// on ANY vehicle — the stop interaction set binds to any
// vehicle the officer approaches." Mechanism, his words: "a
// persona/record for an arbitrary ped or car is created on
// first contact — rolled once, then remembered in the stores
// — exactly as plates already work. The formal pullover
// system (stage-3 initiation, flee rolls, endings) is
// unchanged for initiated stops; what dies is the menus'
// dependency on that lineage."
//
// The architecture is the Vehicle page's own, one level up:
// a CONTACT binding. When no formal stop is active, walking
// up to a pedestrian or an occupied car and pressing D-pad
// Right binds the interaction menus (pages 4/8/24 ped form,
// 11/12/23 window form) to THAT subject: the state the cores
// read is the contact's own record below, the persona is
// reserved through the store's one create path
// (PersonaEnsureSlot — rolled once by the core tick, then
// remembered), the vehicle record resolves through the plate
// cache exactly as a stop's Request ID resolves it, and the
// impairment truth rolls lazily once, at the first question
// or test, on section 18's weights. A live formal stop owns
// the interaction space outright: contacts bind only while
// g_stop.phase == 0, StopBegin clears any binding, and the
// invariant (contact active => no stop active) is what lets
// every core below route through the subject accessors and
// land on the stop's own fields whenever no contact stands —
// the coupled behaviour is the shipped behaviour, unchanged
// instruction for instruction. There is NO flee roll and NO
// scenario on a contact: section 15 belongs to formal stops,
// so a contact driver never flees from a menu, and nothing
// about a contact ever touches TimesStopped (section 16's
// count is per initiated stop).
ContactBind g_contact;

void ContactClear() { g_contact = ContactBind{}; }
// Bind the interaction menus to a subject (first contact):
// fresh contact state, the persona reserved through the
// store's one create path — generation is the core tick's,
// exactly as at StopBegin.
void ContactBindTo(Ped target, Vehicle veh) {
    ContactClear();
    g_contact.active = true;
    g_contact.ped = target;
    g_contact.veh = veh;
    g_contact.personaSlot = PersonaEnsureSlot(int32_t(target));
    StopLogCp(veh ? "contact bind driver" : "contact bind ped");
}
// The contact form of Let Go: no stop exists to end and the
// driver was never tasked or held — releasing the binding is
// the whole act. MenuTick's lapse rule closes the menu
// behind it, the shipped Let Go mechanics.
void ContactLetGo() {
    StopLogCp("contact letgo");
    ContactClear();
}

// ----- the subject accessors -------------------------------------------------
// Every section 17–19 core and row reads its subject through
// these: the contact's record while a contact stands, the
// stop's otherwise. Coupled is not a stored flag either —
// with the invariant above, "a contact stands" IS the mode.
Ped SubjectPed() { return g_contact.active ? g_contact.ped : g_stop.driver; }
Vehicle SubjectVeh() {
    return g_contact.active ? g_contact.veh : g_stop.veh;
}
PersonaRec* SubjectPersona() {
    if (g_contact.active) {
        if (g_contact.personaSlot < 0 || g_contact.personaSlot >= 16)
            return nullptr;
        PersonaRec& p = g_core.personas[g_contact.personaSlot];
        if (!p.used || p.ped != g_contact.ped) return nullptr;
        return &p;
    }
    return StopDriverPersona();
}
int32_t SubjectPersonaSlot() {
    return g_contact.active ? g_contact.personaSlot : g_stop.personaSlot;
}
bool& SubOrderedOut() {
    return g_contact.active ? g_contact.driverOut : g_stop.orderedOut;
}
bool SubjectOrderedOut() { return SubOrderedOut(); }
bool& SubIdRequested() {
    return g_contact.active ? g_contact.idRequested : g_stop.idRequested;
}
bool& SubTicketIssued() {
    return g_contact.active ? g_contact.ticketIssued : g_stop.ticketIssued;
}
bool& SubImpairRolled() {
    return g_contact.active ? g_contact.impairRolled : g_stop.impairRolled;
}
int32_t& SubImpairBac() {
    return g_contact.active ? g_contact.impairBac : g_stop.impairBac;
}
bool& SubImpairDrugs() {
    return g_contact.active ? g_contact.impairDrugs : g_stop.impairDrugs;
}
int32_t& SubQuestionIdx() {
    return g_contact.active ? g_contact.questionIdx : g_stop.questionIdx;
}
bool& SubBreathDone() {
    return g_contact.active ? g_contact.breathDone : g_stop.breathDone;
}
bool& SubSwabDone() {
    return g_contact.active ? g_contact.swabDone : g_stop.swabDone;
}
bool& SubTestRefused() {
    return g_contact.active ? g_contact.testRefused
                            : g_stop.testRefused;
}
bool& SubFriskFound() {
    return g_contact.active ? g_contact.friskFound : g_stop.friskFound;
}
int32_t& SubFriskCount() {
    return g_contact.active ? g_contact.friskCount : g_stop.friskCount;
}
int32_t* SubFriskItems() {
    return g_contact.active ? g_contact.friskItems : g_stop.friskItems;
}
uint32_t& SubAskMask() {
    return g_contact.active ? g_contact.askMask : g_stop.askMask;
}
bool& SubVehRecRolled() {
    return g_contact.active ? g_contact.vehRecRolled : g_stop.vehRecRolled;
}
bool& SubVehInsValid() {
    return g_contact.active ? g_contact.vehInsValid : g_stop.vehInsValid;
}
bool& SubVehRegValid() {
    return g_contact.active ? g_contact.vehRegValid : g_stop.vehRegValid;
}
int32_t& SubOffenceIdx() {
    return g_contact.active ? g_contact.offenceIdx : g_stop.offenceIdx;
}
uint32_t& SubOffenceMask() {
    return g_contact.active ? g_contact.offenceMask : g_stop.offenceMask;
}
// The subject car's log identity, StopLogModel's subject form.
uint32_t SubjectLogModel() {
    const Vehicle v = SubjectVeh();
    return v && ENTITY::DOES_ENTITY_EXIST(v)
               ? uint32_t(ENTITY::GET_ENTITY_MODEL(v))
               : 0;
}

// ----- the contact contexts --------------------------------------------------
// The stop contexts' shapes, on the contact's subject: the
// base is the decoupled contexts' base (on duty, officer on
// foot — the port-correct IS_PED_IN_ANY_VEHICLE test), the
// window form wants the driver seated in the contact car and
// the officer within the walk-up range of HIM (kWalkupRange,
// the window measure; the ped form's kPedRange is the same
// 3.0 m), the ped form wants him standing — a pure ped
// contact's subject is standing by construction, a driver
// contact's once he is ordered out and physically clear.
bool ContactBaseOk(Ped ped, bool ready) {
    if (!g_contact.active || !ready || !g_core.onDuty) return false;
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh) return false;
    return !PED::IS_PED_IN_ANY_VEHICLE(ped, false);
}
bool ContactDriverOut() {
    if (!g_contact.active || !g_contact.driverOut || !g_contact.ped ||
        !ENTITY::DOES_ENTITY_EXIST(g_contact.ped))
        return false;
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh) return false;
    return !PED::IS_PED_IN_ANY_VEHICLE(g_contact.ped, false);
}
bool ContactWindowContext(Ped ped, bool ready) {
    if (!ContactBaseOk(ped, ready)) return false;
    if (!g_contact.veh || g_contact.driverOut) return false;
    if (!ENTITY::DOES_ENTITY_EXIST(g_contact.veh)) return false;
    if (!g_contact.ped || !ENTITY::DOES_ENTITY_EXIST(g_contact.ped))
        return false;
    ProbePhase2Natives();
    if (!g_p2n.seatPed) return false;
    if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(g_contact.veh, -1, false) !=
        g_contact.ped)
        return false;
    if (!PED::IS_PED_IN_ANY_VEHICLE(g_contact.ped, false)) return false;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
    const Vector3 dp = ENTITY::GET_ENTITY_COORDS(g_contact.ped, false);
    return StopDist2D(pp, dp) <= kWalkupRange;
}
bool ContactPedContext(Ped ped, bool ready) {
    if (!ContactBaseOk(ped, ready)) return false;
    if (!g_contact.ped || !ENTITY::DOES_ENTITY_EXIST(g_contact.ped))
        return false;
    if (g_contact.veh) {
        if (!ContactDriverOut()) return false;
    } else {
        ProbePhase2Natives();
        if (!g_p2n.inAnyVeh) return false;
        if (PED::IS_PED_IN_ANY_VEHICLE(g_contact.ped, false))
            return false;
    }
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
    const Vector3 dp = ENTITY::GET_ENTITY_COORDS(g_contact.ped, false);
    return StopDist2D(pp, dp) <= kWalkupRange;
}
// The custody-backed form of the ped context (2026-10-21):
// the subject's seat state is the custody entry's business,
// not the context's — a prisoner SEATED in a vehicle (placed,
// or in the transport van beside the officer) is a valid
// subject while the officer stands within walk-up range of
// HIM. The ped/vehicle contexts above keep their standing
// rules for unclaimed subjects.
bool ContactCustodyContext(Ped ped, bool ready) {
    if (!ContactBaseOk(ped, ready)) return false;
    if (!g_contact.ped || !ENTITY::DOES_ENTITY_EXIST(g_contact.ped))
        return false;
    // The custody resolver's own measure decides for a seated
    // subject: it reads his VEHICLE (CustodyEntryPos), so a
    // prisoner seated in the car beside the officer resolves
    // here exactly as the bind that opened on him did.
    if (CustodySubjectPed(kWalkupRange) == g_contact.ped)
        return true;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
    const Vector3 dp = ENTITY::GET_ENTITY_COORDS(g_contact.ped, false);
    return StopDist2D(pp, dp) <= kWalkupRange;
}
// Page membership under a contact (MenuPageInMenu / MenuTick's
// lapse rules read these through the pages' availability):
// the window pages live while the driver sits in the contact
// car; the ped pages live for a ped contact outright, and for
// a driver contact once the order is given (the shipped ped
// availability's rule — the order is the state truth, the
// actions gate on the stricter standing context).
bool ContactWindowLive() {
    if (!g_contact.active || !g_contact.veh || g_contact.driverOut)
        return false;
    if (!g_contact.ped || !ENTITY::DOES_ENTITY_EXIST(g_contact.ped))
        return false;
    if (!ENTITY::DOES_ENTITY_EXIST(g_contact.veh)) return false;
    ProbePhase2Natives();
    if (!g_p2n.seatPed) return false;
    return VEHICLE::GET_PED_IN_VEHICLE_SEAT(g_contact.veh, -1,
                                            false) == g_contact.ped;
}
bool ContactPedLive() {
    if (!g_contact.active || !g_contact.ped ||
        !ENTITY::DOES_ENTITY_EXIST(g_contact.ped))
        return false;
    if (!g_contact.veh) return true;
    return g_contact.driverOut;
}

// ----- candidate acquisition ---------------------------------------------------
// A contact candidate yields to every other system's actors:
// custody-claimed peds (custody owns them), backup crews and
// the partner, callout scene actors, EMS patients, the
// pursuit's suspect — and on the vehicle side their vehicles
// too. (Checkpoint-detained drivers never appear here: the
// checkpoint runs a formal StopBegin, and contacts bind only
// at phase 0.) The predicates live with their own sections.
bool ContactPedExcluded(Ped t) {
    if (CustodyHasEntry(t)) return true;
    if (BackupPedOwned(t)) return true;
    if (CalloutPedOwned(t)) return true;
    if (EmsPatientOwned(t)) return true;
    if (PursuitPedOwned(t)) return true;
    if (SvcResponderOwned(t)) return true;
    return false;
}
// The owning system's name for a system-owned ped (nullptr =
// not owned): the read-only bind's refusal lines name it, so
// a dead press always says whose ped this is. Custody is NOT
// an owner here — a custody ped binds through the custody
// resolution in ContactTick, with full verbs.
const char* ContactOwnerName(Ped t) {
    if (!t) return nullptr;
    if (BackupPedOwned(t)) return "Backup";
    if (CalloutPedOwned(t)) return "Callout";
    if (EmsPatientOwned(t)) return "EMS";
    if (PursuitPedOwned(t)) return "Pursuit";
    if (SvcResponderOwned(t)) return "Tow service";
    return nullptr;
}
// The bound subject is under a read-only bind RIGHT NOW: the
// bind was armed as owned, he still belongs to that system,
// and custody has not claimed him since (a claim promotes
// the binding to a full custody-backed one — the custody
// entry is the authority from that moment).
bool ContactSubjectOwned() {
    if (!g_contact.active || !g_contact.owned || !g_contact.ped)
        return false;
    if (CustodyHasEntry(g_contact.ped)) return false;
    return ContactOwnerName(g_contact.ped) != nullptr;
}
bool ContactVehExcluded(Vehicle v) {
    if (BackupVehOwned(v)) return true;
    if (CalloutVehOwned(v)) return true;
    if (PursuitVehOwned(v)) return true;
    return false;
}
bool g_contactProbed = false;
bool g_contactClosestPed = false;
void ProbeContactNatives() {
    if (g_contactProbed) return;
    g_contactProbed = true;
    g_contactClosestPed =
        nativeIsAvailable(0x72e575062e5d1004ULL); // GET_CLOSEST_PED
}
// The nearest on-foot pedestrian at hand: the custody
// tackle's own probe shape (GET_CLOSEST_PED, then the
// port-correct in-vehicle and distance verifies).
bool ContactPedCandidate(Ped officer, Ped& out) {
    out = 0;
    ProbeContactNatives();
    if (!g_contactClosestPed) return false;
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh) return false;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(officer, false);
    Ped near = 0;
    if (!PED::GET_CLOSEST_PED(pp, kWalkupRange, true, true, &near,
                              false, false, -1))
        return false;
    if (!near || near == officer) return false;
    if (!ENTITY::DOES_ENTITY_EXIST(near) ||
        ENTITY::IS_ENTITY_DEAD(near, true))
        return false;
    if (PED::IS_PED_IN_ANY_VEHICLE(near, false)) return false;
    const Vector3 np = ENTITY::GET_ENTITY_COORDS(near, false);
    if (StopDist2D(pp, np) > kWalkupRange) return false;
    if (ContactPedExcluded(near)) return false;
    out = near;
    return true;
}
// The read-only acquisition probe (2026-10-21): the same
// closest-ped shape as ContactPedCandidate, but the candidate
// is a system-owned ped and his seat state is his owner's
// business (a backup driver seated in his unit still opens
// the menu — identity and Info are the point). Custody peds
// never land here (the custody resolution runs first, and
// ContactOwnerName has no custody leg).
bool ContactOwnedCandidate(Ped officer, Ped& out) {
    out = 0;
    ProbeContactNatives();
    if (!g_contactClosestPed) return false;
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh) return false;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(officer, false);
    Ped near = 0;
    if (!PED::GET_CLOSEST_PED(pp, kWalkupRange, true, true, &near,
                              false, false, -1))
        return false;
    if (!near || near == officer) return false;
    if (!ENTITY::DOES_ENTITY_EXIST(near) ||
        ENTITY::IS_ENTITY_DEAD(near, true))
        return false;
    const Vector3 np = ENTITY::GET_ENTITY_COORDS(near, false);
    if (StopDist2D(pp, np) > kWalkupRange) return false;
    if (!ContactOwnerName(near)) return false;
    out = near;
    return true;
}
// Bind read-only onto a system-owned ped: a normal ped-form
// contact (the persona record is his, rolled once by the
// store's one create path) with the owned flag armed.
void ContactBindOwned(Ped target) {
    ContactBindTo(target, 0);
    g_contact.owned = true;
    StrBuf line;
    line.Add("contact bind owned ");
    line.Add(ContactOwnerName(target));
    StopLogCp(line.buf);
}
// The nearest occupied car at hand: the standalone vehicle
// arm's candidate probe (the closest vehicle within the
// zone, the responder truck already excluded inside it),
// with its driver seated and neither of them excluded.
bool ContactDriverCandidate(Ped officer, Vehicle& vehOut,
                            Ped& drvOut) {
    vehOut = 0;
    drvOut = 0;
    const Vehicle cand = StopVehicleCandidate(officer);
    if (!cand) return false;
    if (ContactVehExcluded(cand)) return false;
    ProbePhase2Natives();
    if (!g_p2n.seatPed || !g_p2n.inAnyVeh) return false;
    const Ped drv = VEHICLE::GET_PED_IN_VEHICLE_SEAT(cand, -1, false);
    if (!drv || !ENTITY::DOES_ENTITY_EXIST(drv) ||
        ENTITY::IS_ENTITY_DEAD(drv, true))
        return false;
    if (!PED::IS_PED_IN_ANY_VEHICLE(drv, false)) return false;
    if (ContactPedExcluded(drv)) return false;
    vehOut = cand;
    drvOut = drv;
    return true;
}
// The standing prompt: the shipped walk-up line, verbatim
// (a corner hint — see CornerHintPost).
void ContactPrompt() {
    CornerHintPost("~INPUT_FRONTEND_RIGHT~ Speak with driver");
}
void StopComboSuppressMelee(); // section 20 (the arm's punch
                               // suppression, shared verbatim)
void VehPageBindTo(Vehicle veh); // section 20 addendum (the
                                 // Vehicle page's binding)
// A bound window press: beside the car it arms the Right + A
// combo exactly as the coupled zone does (section 20) — A
// opens the Vehicle page on the contact's car, the lapse
// (resolved in ContactTick) opens the Traffic Stop page;
// clear of the car it opens the page at once.
void ContactWindowPress(Ped ped) {
    if (g_contact.veh && ENTITY::DOES_ENTITY_EXIST(g_contact.veh)) {
        const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(g_contact.veh, false);
        if (StopDist2D(pp, vp) <= kWalkupRange) {
            g_stopRightArmAt = MISC::GET_GAME_TIMER();
            g_stopRightArmPed = false;
            g_stopRightArmVeh = g_contact.veh;
            g_stopRightArmSolo = false;
            return;
        }
    }
    g_menu.open = true;
    g_menu.page = 11;
    g_menu.row = 0;
    MenuCaptureInput();
}
// A bound ped press: the same combo discipline by the
// subject's car (a driver ordered out, standing by it) — A
// opens the Vehicle page, the lapse opens the ped page; a
// pure ped contact has no car, so its press opens at once.
void ContactPedPress(Ped ped) {
    if (g_contact.veh && ENTITY::DOES_ENTITY_EXIST(g_contact.veh)) {
        const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(g_contact.veh, false);
        if (StopDist2D(pp, vp) <= kWalkupRange) {
            g_stopRightArmAt = MISC::GET_GAME_TIMER();
            g_stopRightArmPed = true;
            g_stopRightArmVeh = g_contact.veh;
            g_stopRightArmSolo = false;
            return;
        }
    }
    g_menu.open = true;
    g_menu.page = 4;
    g_menu.row = 0;
    MenuCaptureInput();
}
// The held-ped reopen watch (the strand fix's belt): while a
// grab stands and the held ped is not the bound subject, the
// held branch's prompt can still be suppressed — by a menu
// session, the shell, a formal stop, another binding, a
// named D-pad Right owner, a seat state, or plain range when
// an attach has broken. Name the suppressor in the stop log
// ONCE per change, so a residual strand is log-visible
// instead of silent. The tracker resets when the grab ends
// or the binding lands on the held ped; the open state (the
// branch posts) logs nothing — the prompt is its own signal.
int32_t g_heldReopenWhy = 0; // 0 = untracked, 9 = open
void HeldReopenWatch(Ped ped, bool ready) {
    const Ped held = CustodyHeldPed();
    if (!held || (g_contact.active && g_contact.ped == held)) {
        g_heldReopenWhy = 0;
        return;
    }
    int32_t why = 9; // open: the held branch posts the prompt
    if (!ENTITY::DOES_ENTITY_EXIST(held) ||
        ENTITY::IS_ENTITY_DEAD(held, true))
        why = 1; // gone
    else if (g_contact.active)
        why = 2; // bound to another subject
    else if (g_menu.open)
        why = 3; // a menu session owns the pad
    else if (CompShellOpen() || g_place.active)
        why = 4; // shell / placement
    else if (g_stop.phase != 0)
        why = 5; // a formal stop owns the space (its own ped
                 // path covers the held ped if he is its
                 // driver)
    else if (!g_core.onDuty)
        why = 6; // off duty (custody unwinds with it)
    else if (!ready)
        why = 7; // no live officer
    else if (DutyPointHolds() || GaragePromptHolds() ||
             CalloutHolds() || ChkPromptHolds())
        why = 8; // a named D-pad Right owner holds the press
                 // (CustodyHolds no longer listed: since the
                 // 2026-10-21 resolution order, custody itself
                 // never suppresses the held reopen)
    else {
        ProbePhase2Natives();
        if (!g_p2n.inAnyVeh ||
            PED::IS_PED_IN_ANY_VEHICLE(ped, false) ||
            PED::IS_PED_IN_ANY_VEHICLE(held, false))
            why = 7; // a seat state (officer or held ped)
        else {
            const Vector3 pp =
                ENTITY::GET_ENTITY_COORDS(ped, false);
            const Vector3 dp =
                ENTITY::GET_ENTITY_COORDS(held, false);
            if (StopDist2D(pp, dp) > kWalkupRange) why = 10;
        }
    }
    if (why != g_heldReopenWhy) {
        g_heldReopenWhy = why;
        if (why != 9) {
            static const char* const kWhy[11] = {
                "", "gone", "bound", "menu", "shell", "phase",
                "offduty", "seat", "holds", "", "range"};
            StrBuf line;
            line.Add("held reopen suppressed why=");
            line.Add(kWhy[why]);
            StopLogCp(line.buf);
        }
    }
}
// The contact tick, from PulloverTick beside the standalone
// vehicle arm (every phase; it stands down itself): binding
// supervision, the section 27 mirror, the arm's resolution,
// and — menu closed, no stop in the world — the prompts, the
// openers and first-contact acquisition.
void ContactTick(Ped ped, bool ready) {
    ProbeContactNatives();
    // Supervision: a binding whose subject is gone or dead,
    // whose officer went off duty or walked away, or that a
    // formal stop superseded, lapses — the menus it holds
    // close behind it through their availability rules
    // (MenuTick). A custody claim NEVER retires the binding
    // (2026-10-21, generalizing the 2026-10-20 held-state
    // strand fix to every custody state): the binding is the
    // menu's view onto the subject, the custody entry is his
    // state authority, and the two coexist — the officer keeps
    // his door to the Custody page's verbs (Release, Cuff /
    // Uncuff, Cancel Transport) for a detained, arrested,
    // held, placed or transported prisoner exactly as for a
    // standing contact, and the custody resolution below
    // re-derives the same binding from the entry when it was
    // never made (or already lapsed).
    if (g_contact.active) {
        bool dead = !g_core.onDuty || g_stop.phase != 0 ||
                    !g_contact.ped ||
                    !ENTITY::DOES_ENTITY_EXIST(g_contact.ped) ||
                    ENTITY::IS_ENTITY_DEAD(g_contact.ped, true);
        if (!dead && ready) {
            const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
            const Vector3 dp =
                ENTITY::GET_ENTITY_COORDS(g_contact.ped, false);
            if (StopDist2D(pp, dp) > 30.0f) dead = true;
        }
        if (dead) {
            ContactClear();
            StopLogCp("contact clear");
        }
    }
    HeldReopenWatch(ped, ready);
    // The order-out menu switch, mirrored (section 27): on
    // the rising edge of the contact driver standing clear of
    // his car, an open family-5 page becomes the ped page in
    // place. A closed menu stays closed.
    {
        const bool out = ContactDriverOut();
        if (out && !g_contact.outPrev && g_menu.open &&
            MenuFamilyOf(g_menu.page) == 5) {
            g_menu.page = 4;
            g_menu.row = 0;
        }
        g_contact.outPrev = out;
    }
    if (g_menu.open || CompShellOpen() || g_place.active)
        return;
    if (g_stop.phase != 0 || !ready) return;
    // A pending contact arm resolves here, in its own tick,
    // as the coupled arm resolves in StopVehicleTick: A inside
    // the window opens the Vehicle page on the armed car; the
    // lapse fires the deferred interaction page. (At phase 0
    // every non-solo arm is a contact arm — the coupled arm's
    // contexts are phase-2 states, and StopEnd clears pending
    // arms with its stop.)
    if (g_stopRightArmAt && !g_stopRightArmSolo) {
        StopComboSuppressMelee();
        const int32_t now = MISC::GET_GAME_TIMER();
        if (StopPadJust(kCtrlAccept)) {
            const Vehicle av = g_stopRightArmVeh;
            g_stopRightArmAt = 0;
            g_stopRightArmVeh = 0;
            if (av && ENTITY::DOES_ENTITY_EXIST(av)) {
                VehPageBindTo(av);
                g_menu.open = true;
                g_menu.page = 5;
                g_menu.row = 0;
                MenuCaptureInput();
            }
            return;
        }
        if (now - g_stopRightArmAt >= kStopComboWindowMs) {
            const bool pedForm = g_stopRightArmPed;
            g_stopRightArmAt = 0;
            g_stopRightArmVeh = 0;
            if (pedForm && ContactPedContext(ped, ready)) {
                g_menu.open = true;
                g_menu.page = 4;
                g_menu.row = 0;
                MenuCaptureInput();
            } else if (!pedForm && ContactWindowContext(ped, ready)) {
                g_menu.open = true;
                g_menu.page = 11;
                g_menu.row = 0;
                MenuCaptureInput();
            }
        }
        return;
    }
    if (!g_core.onDuty) return;
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh) return;
    if (PED::IS_PED_IN_ANY_VEHICLE(ped, false)) return;
    if (g_contact.active) {
        // The bound subject: prompt + opener, the shipped
        // ticks' shape — the two forms mutually exclusive by
        // the subject's seat state, as in the stop. A subject
        // with a custody entry takes the custody form first:
        // his seat state is the entry's (a prisoner seated in
        // the transport beside the officer still opens the
        // Ped page — the reported dead press of 2026-10-21).
        if (CustodyHasEntry(g_contact.ped) &&
            ContactCustodyContext(ped, ready)) {
            ContactPrompt();
            if (StopPadJust(kCtrlRight)) {
                g_menu.open = true;
                g_menu.page = 4;
                g_menu.row = 0;
                MenuCaptureInput();
            }
            return;
        }
        if (ContactWindowContext(ped, ready)) {
            ContactPrompt();
            if (StopPadJust(kCtrlRight)) ContactWindowPress(ped);
            return;
        }
        if (ContactPedContext(ped, ready)) {
            ContactPrompt();
            if (StopPadJust(kCtrlRight)) ContactPedPress(ped);
            return;
        }
        // A press that lands on no context is never silent:
        // the binding holds another subject (or this one is
        // out of reach) — name it in the feed, once per press.
        if (StopPadJust(kCtrlRight))
            Notify("Stop The Ped - stand by the subject");
        return;
    }
    // Unbound: the named D-pad Right owners stand down first
    // (the standalone arm's Holds family) — a press they own
    // never binds a contact. CustodyHolds is NOT in this list:
    // it claims the press wherever a custody subject stands,
    // but no custody press surface opens the menu for a
    // generic custody ped, so yielding to it here was a dead
    // press (and it silently shadowed the 2026-10-20 held
    // branch below this check — the strand fix never fired).
    // The custody resolution runs first instead; CustodyHolds
    // still guards the candidate path below (its tackle leg).
    if (DutyPointHolds() || GaragePromptHolds() ||
        CalloutHolds() || ChkPromptHolds())
        return;
    // The custody resolution (2026-10-21, generalizing the
    // 2026-10-20 held-ped strand fix to EVERY custody state):
    // the nearest live custody ped within walk-up range —
    // detained, arrested, held, following, entering, SEATED
    // in a vehicle, IN TRANSPORT, tackled, releasing — binds
    // from his entry and opens the Ped page; the Custody page
    // behind it acts on the entry (Release, Cuff / Uncuff,
    // Cancel Transport included). His report, verbatim
    // shape: an arrested ped being transported, the officer
    // standing next to the transport — the exclusion barred
    // the candidate, supervision had retired the binding, and
    // the press died. Custody's own presses keep precedence:
    // at the cells point the press books, and a sprint press
    // at a fleeing ped tackles — both contexts are checked
    // before the bind consumes the press (the prompt still
    // posts; only the bind yields).
    {
        const Ped cp = CustodySubjectPed(kWalkupRange);
        if (cp && ENTITY::DOES_ENTITY_EXIST(cp) &&
            !ENTITY::IS_ENTITY_DEAD(cp, true)) {
            ContactPrompt();
            if (StopPadJust(kCtrlRight)) {
                Ped tgt = 0;
                if (CustodyCellsContext(ped) < 0 &&
                    !CustodyTackleContext(ped, tgt)) {
                    ContactBindTo(cp, 0);
                    StopLogCp("contact bind custody");
                    ContactPedPress(ped);
                }
            }
            return;
        }
    }
    if (CustodyHolds()) return;
    if (!StopPadJust(kCtrlRight)) return;
    // First contact: a pedestrian at hand binds as a ped
    // contact (his press opens the ped page — no car, no arm);
    // a system-owned ped at hand binds READ-ONLY (the menu
    // opens — identity, Info and the read-only verbs; the
    // Custody entry is inert, named by ContactOwnerName);
    // else a seated driver at hand binds with his car (his
    // press arms the combo beside it, the coupled shape).
    Ped target = 0;
    if (ContactPedCandidate(ped, target)) {
        ContactBindTo(target, 0);
        ContactPedPress(ped);
        return;
    }
    Ped ownedPed = 0;
    if (ContactOwnedCandidate(ped, ownedPed)) {
        ContactBindOwned(ownedPed);
        ContactPedPress(ped);
        return;
    }
    Vehicle veh = 0;
    Ped driver = 0;
    if (ContactDriverCandidate(ped, veh, driver)) {
        ContactBindTo(driver, veh);
        ContactWindowPress(ped);
        return;
    }
}

// The context itself. The on-foot test is IS_PED_IN_ANY_VEHICLE
// — NOT GET_VEHICLE_PED_IS_IN == 0: on this port that native
// keeps returning the officer's last vehicle after he steps out,
// so the == 0 form never passed at a window (convicted on
// hardware 2026-10-18 by the gate's own log: "walkup refuse
// why=onfoot" — section 21.8). IS_PED_IN_ANY_VEHICLE is the
// test the original and shipped MG use as the gate everywhere
// (and DoorLock already used here); the range is the stop's own
// 2D measure, officer to driver ped. The driver
// must be IN the car: once he has been ordered out (section 18)
// the window context is dead and the ped context owns the
// interaction — the two contexts are mutually exclusive by the
// driver's seat state, which is what routes the interaction
// here (the Traffic Stop menu, on D-pad Right — the opener
// swap (section 25.4) held it on LB + D-pad Left for a day
// before section 28 returned it) and to the Stop The Ped
// page there (D-pad Right).
// CALLER DISCIPLINE (defect fix, 2026-10-18 §21.5 addendum):
// never call this — or StopPedContext / StopSearchContext /
// StopNearStopCar — in the inline form
// F(ped, PlayerReady(ped)). C++ leaves the order in which the
// two arguments are evaluated unspecified, and this compiler
// evaluates the plain `ped` read FIRST: the context receives
// the local's initial 0, not the handle PlayerReady is about
// to write through the reference (verified in the compiled
// binary: the argument register is loaded with literal 0 at
// every such site). Entity 0's coords sit at the world origin,
// so the range term fails wherever the officer actually stands
// and every action gated this way refused at the window.
// Sequence it instead, as the ticks and the *Holds readers do:
//     Ped ped = 0;
//     const bool ready = PlayerReady(ped);
//     ... F(ped, ready) ...
bool StopWalkupContext(Ped ped, bool ready) {
    if (g_contact.active) return ContactWindowContext(ped, ready);
    Pullover& s = g_stop;
    if (s.phase != 2 || !ready) return false;
    if (s.orderedOut) return false;
    if (!s.driver || !ENTITY::DOES_ENTITY_EXIST(s.driver))
        return false;
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh) return false;
    if (PED::IS_PED_IN_ANY_VEHICLE(ped, false)) return false;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
    const Vector3 dp = ENTITY::GET_ENTITY_COORDS(s.driver, false);
    return StopDist2D(pp, dp) <= kWalkupRange;
}
// The context for readers outside the stop (DoorLock's yield):
// the same computation against the live player.
bool StopWalkupHolds() {
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    return StopWalkupContext(ped, ready);
}

// The window actions' gate (section 21.6 addendum): the same
// verdict as StopWalkupContext — the context itself is
// unchanged — but a refusal names its failing term in the
// stop log, with the measured distance when the range is the
// term that failed. The evidence chain through the fixed
// build (call sites sequenced and verified in the binary;
// every native the context consults registered; the Driver
// page's own lapse rule proving phase 2 at the press) leaves
// no statically visible failing term, so the context now
// reports itself on the next hardware run instead of
// refusing silently. Press-time only: the per-frame readers
// (the ticks, StopWalkupHolds) keep the plain context and
// never log.
bool StopWalkupGate(Ped ped, bool ready) {
    // A contact's refusal is the contact context's plain
    // verdict (no stop-flavoured evidence line — there is no
    // stop to evidence).
    if (g_contact.active) return ContactWindowContext(ped, ready);
    if (StopWalkupContext(ped, ready)) return true;
    Pullover& s = g_stop;
    const char* why = "dist";
    int32_t dist10 = -1;
    if (!ready) {
        why = "ready";
    } else if (s.phase != 2) {
        why = "phase";
    } else if (s.orderedOut) {
        why = "orderedout";
    } else if (!s.driver || !ENTITY::DOES_ENTITY_EXIST(s.driver)) {
        why = "driver";
    } else {
        ProbePhase2Natives();
        if (!g_p2n.inAnyVeh) {
            why = "vehprobe";
        } else if (PED::IS_PED_IN_ANY_VEHICLE(ped, false)) {
            why = "onfoot";
        } else {
            const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
            const Vector3 dp = ENTITY::GET_ENTITY_COORDS(s.driver, false);
            dist10 = int32_t(StopDist2D(pp, dp) * 10.0f);
        }
    }
    StrBuf line;
    line.Add("walkup refuse why=");
    line.Add(why);
    if (dist10 >= 0) {
        line.Add(" dist10=");
        line.Num(dist10);
    }
    StopLogCp(line.buf);
    return false;
}
// The ID card (StarkillerVv's order, 2026-10-29): LSPDFR's
// "STATE ISSUED IDENTIFICATION" card, posted by
// StopRequestIdCore at the genuine presentation — the
// messagetext feed post on the callout card's machinery
// (callouts.cpp's CalloutPostCard is the tree's reference
// call). The texture slots carried CHAR_CALL911 in both
// slots — swapped 2026-11-01 from the original
// char_multiplayer (the freemode silhouette, first use on
// this port) after his hardware photo showed that texture
// rendering as corrupted blocks on this port, while the
// card's text and layout passed; CHAR_CALL911 is the pair
// the dispatch card (callouts.cpp) and the Speed Radar post
// (tools.cpp) already render with on this port. Swapped
// again 2026-11-15, his order: the slots now carry the
// SUBJECT'S OWN FACE — a runtime ped headshot on the
// CompuTeLink person page's proven path
// (REGISTER_PEDHEADSHOT / IS_PEDHEADSHOT_READY /
// GET_PEDHEADSHOT_TXD_STRING, the txd string in both
// slots, exactly as that page's DRAW_SPRITE(txd, txd)
// addresses it; the holder below). CHAR_CALL911 remains
// only as the not-ready fallback, for a press that lands
// before the subject's shot is ready.
// IsImportant true, icon 0, the persona's name as
// subtitle AND as the blue
// first body line, the gender / born line under it. Two
// body components, LSPDFR's construction: "~b~" + name,
// then "~y~~n~" + gender + "~w~, Born: ~y~" + the birthday
// in short date form (M/D/YYYY, no leading zeros). The data
// is the bound persona's own: the name is the very string
// the reveal just built (StopDriverName), gender is the
// persona's code (0 male / 1 female — the records.h
// convention, texted Male / Female as LSPDFR carries it),
// and the birthday is RecDob's seed derivation — the same
// one the computer's person page reads, no stored field, no
// second formula. The ender is this family's first use
// outside the card sites, so the post is probe-gated on a
// file-local lazy availability check (IdCardEnderReady,
// below) — the ThefeedRemoveReady pattern (core.cpp).
// Without the ender there is NO post at
// all: a flattened Notify ticker is not a substitute for
// this card. (The reveal's own "name - licence" Notify
// line, which used to post above the card and duplicated
// the name the card already carries, was removed whole on
// his 2026-11-15 order — the card is the only ID display
// now, so a missing ender leaves the reveal silent, as
// the refusals above it already were.)
constexpr uint64_t kHashThefeedPostMessagetext =
    0x3b81b9627e7885cfULL;  // END_TEXT_COMMAND_THEFEED_POST_
                            // MESSAGETEXT (the hash g_con
                            // .msgText probes in callouts.cpp)
bool g_idCardProbed = false;
bool g_idCardOk = false;
bool IdCardEnderReady() {
    if (!g_idCardProbed) {
        g_idCardProbed = true;
        g_idCardOk = nativeIsAvailable(kHashThefeedPostMessagetext);
    }
    return g_idCardOk;
}
// ----- the card's face (his order, 2026-11-15) ------------------------------
// The subject's headshot, held file-locally on the
// CompuTeLink discipline (records_computelink.cpp's
// CompHeadshotWant / CompHeadshotRelease): registered
// EARLY — IdCardFaceTick runs every frame from PulloverTick
// and wants the CURRENT subject's shot while his ID is
// still unrequested, so by the time the officer has walked
// up and pressed Request ID the shot is ready; released
// the moment the subject changes, vanishes, or the ID is
// taken (headshot handles are a finite pool — one leaked
// registration per stop would exhaust it). Probe-gated on
// the same lazy pattern as the ender above; without the
// family there is no face and the card keeps its
// CHAR_CALL911 pair.
constexpr uint64_t kHashRegisterPedHeadshot =
    0x5ccf05d0032b9864ULL;  // REGISTER_PEDHEADSHOT
constexpr uint64_t kHashIsPedHeadshotReady =
    0x1b28b340344ba310ULL;  // IS_PEDHEADSHOT_READY
constexpr uint64_t kHashGetPedHeadshotTxd =
    0xe1afe5e1e834bbf0ULL;  // GET_PEDHEADSHOT_TXD_STRING
constexpr uint64_t kHashUnregisterPedHeadshot =
    0x326ed9dd64134d76ULL;  // UNREGISTER_PEDHEADSHOT
bool g_idFaceProbed = false;
bool g_idFaceOk = false;
int64_t g_idFaceHs = 0;  // live headshot handle (0 = none)
Ped g_idFacePed = 0;     // the ped the handle belongs to
char g_idFaceTxd[64] = {};  // the ready shot's txd string
bool IdCardFaceReady() {
    if (!g_idFaceProbed) {
        g_idFaceProbed = true;
        g_idFaceOk =
            nativeIsAvailable(kHashRegisterPedHeadshot) &&
            nativeIsAvailable(kHashIsPedHeadshotReady) &&
            nativeIsAvailable(kHashGetPedHeadshotTxd) &&
            nativeIsAvailable(kHashUnregisterPedHeadshot);
    }
    return g_idFaceOk;
}
void IdCardFaceRelease() {
    if (g_idFaceHs && g_idFaceOk)
        PED::UNREGISTER_PEDHEADSHOT(Any(g_idFaceHs));
    g_idFaceHs = 0;
    g_idFacePed = 0;
    g_idFaceTxd[0] = '\0';
}
void IdCardFaceTick() {
    const Ped subj = SubjectPed();
    if (!subj || SubIdRequested() || !IdCardFaceReady() ||
        !ENTITY::DOES_ENTITY_EXIST(subj)) {
        IdCardFaceRelease();
        return;
    }
    if (g_idFaceHs && g_idFacePed == subj) return;
    IdCardFaceRelease();
    g_idFaceHs = int64_t(PED::REGISTER_PEDHEADSHOT(subj));
    g_idFacePed = subj;
}
// The face for the card, or nullptr when the subject's
// shot is not ready yet (or the family is missing): the
// caller falls back to the CHAR_CALL911 pair.
const char* IdCardFaceTxd() {
    if (!g_idFaceHs || !IdCardFaceReady()) return nullptr;
    if (!PED::IS_PEDHEADSHOT_READY(Any(g_idFaceHs)))
        return nullptr;
    if (!g_idFaceTxd[0]) {
        const char* t =
            PED::GET_PEDHEADSHOT_TXD_STRING(Any(g_idFaceHs));
        if (!t) return nullptr;
        int32_t i = 0;
        while (t[i] && i < 63) {
            g_idFaceTxd[i] = t[i];
            ++i;
        }
        g_idFaceTxd[i] = '\0';
    }
    return g_idFaceTxd[0] ? g_idFaceTxd : nullptr;
}
void StopPostIdCard(const PersonaRec& p, const char* name) {
    if (!IdCardEnderReady()) return;
    int32_t d = 0, m = 0, y = 0;
    RecDob(p.seed, d, m, y);
    StrBuf line1;
    line1.Add("~b~");
    line1.Add(name);
    StrBuf line2;
    line2.Add("~y~~n~");
    line2.Add(p.gender == 1 ? "Female" : "Male");
    line2.Add("~w~, Born: ~y~");
    line2.Num(m);
    line2.Add("/");
    line2.Num(d);
    line2.Add("/");
    line2.Num(y);
    const char* face = IdCardFaceTxd();
    HUD::BEGIN_TEXT_COMMAND_THEFEED_POST("STRING");
    HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(line1.buf);
    HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(line2.buf);
    HUD::END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT(
        face ? face : "CHAR_CALL911",
        face ? face : "CHAR_CALL911", true, 0,
        "STATE ISSUED IDENTIFICATION", name);
}
// Request ID: reveal the persona into the readout and mark
// the driver identified on his record. ONE implementation for
// both interaction pages (the Pullover page at the window,
// section 17; the Stop The Ped page at the ped, section 18) —
// the caller passes its own context verdict and refusal line,
// because the two contexts are different places to stand. A
// repeat press is a harmless no-op: he already has the ID. It
// does NOT count anything: TimesStopped rose at the arrival
// (§16), never here. The idRequested flag is stop-scoped, so
// an ID taken at the window carries to the ped page and back.
void StopRequestIdCore(bool contextOk, const char* refuseLine) {
    if (!contextOk) {
        Notify(refuseLine);
        return;
    }
    if (SubIdRequested()) return; // already have it
    PersonaRec* p = SubjectPersona();
    if (!p || !p->ready) {
        Notify("Driver ID unavailable");
        return;
    }
    SubIdRequested() = true;
    p->identified = 1;
    g_core.dirty = true;
    // The reveal is also when the stop learns the vehicle's
    // record (section 19): rolled once, here, so the readout
    // rows and the record offences' detection read one truth.
    StopRollVehRecord();
    StrBuf name;
    StopDriverName(*p, name);
    // The ID card rides the same moment: the subject has
    // just handed his ID over, so the card shows it. It
    // posts ONLY here — the early return above means a
    // repeat press (ID already requested) never re-posts it,
    // and the context / persona refusals return before this
    // point, so a refused or unavailable ID shows no card.
    // The card is the ONLY display (his order, 2026-11-15):
    // the "name - licence Valid" Notify line that used to
    // post above it duplicated the name the card already
    // carries, and is gone whole — licence state and wanted
    // status live on the menu's Info readout and the
    // computer's person page, as they already did.
    StopPostIdCard(*p, name.buf);
}
// The window form (Pullover page): gated on the walk-up
// context at press time — pressed from the car (the page is
// reachable in the patrol car via LB + Up), it refuses with a
// feed line and changes nothing.
void StopRequestId() {
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    StopRequestIdCore(StopWalkupGate(ped, ready),
                      "Request ID - step to the driver's window");
}
// (Section 17's generic Ticket row lived here until section 19
// replaced it with the offence citation: the Offence picker and
// the Issue Ticket core are in the section 19 block below, after
// the Stop The Ped block — one implementation for both pages.)
// The walk-up's per-frame work, from PulloverTick inside the
// active stop: the standing prompt, and the D-pad Right
// menu open. Inert while the menu is open (the menu owns the
// pad then — the same press navigates), and during marker
// placement (its capture owns the interaction space).
void StopWalkupTick(Ped ped, bool ready) {
    if (g_menu.open || CompShellOpen() || g_place.active)
        return;
    if (!StopWalkupContext(ped, ready)) return;
    // The prompt: re-posted every frame while the context
    // holds, so it lives exactly as long as the context does
    // and leaves nothing behind when he steps away. It was
    // the game's own help text (the original LSPDNX's
    // station-prompt pattern verbatim — BEGIN/END_TEXT_
    // COMMAND_DISPLAY_HELP, dev_ng commands_hud.sch:2459/
    // 2462) until 2026-10-20: the game's help bar gives no
    // control over its background, so the prompt is now a
    // corner hint (see CornerHintPost) — same line, same
    // top-left spot, background at alpha 128.
    CornerHintPost("~INPUT_FRONTEND_RIGHT~ Speak with driver");
    // D-pad Right opens the Traffic Stop menu (section 28:
    // StarkillerVv 2026-10-19 reversed the section 25.4 swap —
    // "Return traficstop menu to dpad right. Lb+dpad left is
    // for pullover menu" — so the chord now opens the Pullover
    // page from Run's opener chain and this context is back to
    // its section 25 shape). One press, the ped page's own
    // shape: inside the vehicle-menu zone (by the stop car)
    // the press arms the Right + A combo window (section 20)
    // and the vehicle tick resolves it — A opens the Vehicle
    // page, the lapse opens this page; outside the zone the
    // press opens this page at once. StopPadJust stands the
    // press down while LB is held, so a bumper chord never
    // fires it. DoorLock yields the press while the context
    // holds (see DoorLockTick), and the headlight handler is
    // inert on foot (its gate is driving-only). The walk-up
    // context itself is the section 17 gate, unchanged.
    if (StopPadJust(kCtrlRight)) {
        if (StopNearStopCar(ped, ready)) {
            g_stopRightArmAt = MISC::GET_GAME_TIMER();
            g_stopRightArmPed = false;
            g_stopRightArmVeh = g_stop.veh;
            g_stopRightArmSolo = false;
            return;
        }
        g_menu.open = true;
        g_menu.page = 11;
        g_menu.row = 0;
        MenuCaptureInput();
        return;
    }
}

// ----- Stop The Ped menu page (page 4) ----------------------------------------
// The ped menu's main page: ACTIONS ONLY — Request ID (one
// shared implementation), Question, Ask Questions and Frisk,
// and the entry rows to the Tests (page 8) and Custody (page
// 14) subpages. The seven readouts that headed this page
// until now moved to their own Info subpage (page 24, below)
// in the section 18 amendment (StarkillerVv, 2026-10-19:
// "Stop the ped should have its info page (like traffic
// stop) so the ped page is less crowded") — the Traffic Stop
// menu's Info split (section 25) mirrored one family over:
// same shared readout implementation, same derivations, one
// page in. Section 21 split the rest of the page along the
// same lines as the Pullover page: the tests and the ticket
// sit one page in, on Tests. Every action gates on its
// context at press time and refuses with a feed line otherwise
// (section 17's discipline): the ped actions want the officer
// standing by the driver. Section 18's Search Vehicle row is
// GONE from here — the vehicle search moved to the section 20
// Vehicle menu's compartment sub-page, by the car. There is
// NO End Stop row — the stop is ended from the traffic stop
// menu, as before. The Detain/Arrest rows this page once
// deliberately lacked live on the Custody subpage (page 14,
// CUSTODY.md), entered from the row above. The Ask Questions
// entry (row 2, the section 26 amendment, 2026-10-19: "should
// have the same page/choices on Ped stop") opens the SAME
// Questions subpage (page 23) the Traffic Stop menu opens —
// one page, one question set, one answer derivation; B from
// it returns here. The Info entry sits LAST (row 6): page
// 11's pattern is actions, then Info, then the terminal row
// (Let Go) — this page has no terminal row, so Info closes
// the page, the closest mirror.
constexpr int32_t kPedMenuRows = 7;
int32_t PedMenuRowCount() { return kPedMenuRows; }
void PedMenuRow(int32_t row, const char*& label, StrBuf& value) {
    switch (row) {
        case 0:
            label = "Request ID";
            value.Add(SubIdRequested() ? "Requested" : "Request");
            break;
        case 1: {
            label = "Question";
            int32_t q = SubQuestionIdx();
            if (q < 0 || q > 2) q = 0;
            value.Add(kStpQuestionNames[q]);
            break;
        }
        case 2: {
            // The Ask Questions entry (section 26 amendment):
            // the same subpage the Traffic Stop menu's entry
            // opens, with the same asked-count value form.
            label = "Ask Questions";
            int32_t asked = 0;
            const int32_t nq = TrafficStopQuestionsRowCount();
            for (int32_t i = 0; i < nq; ++i)
                if (SubAskMask() & (1u << i)) ++asked;
            if (asked) {
                value.Num(asked);
                value.Add(" asked");
            } else {
                value.Add("Open");
            }
            break;
        }
        case 3:
            label = "Frisk";
            value.Add(SubFriskFound() ? "Found item" : "Frisk");
            break;
        case 4:
            label = "Tests & Citation";
            value.Add("Open");
            break;
        case 5:
            label = "Custody";
            value.Add("Open");
            break;
        case 6: {
            // The Info entry (the section 18 amendment): the
            // seven readouts' subpage (page 24, below). The
            // value names the driver once his ID is in at this
            // stop — page 11's Info entry's habit, verbatim.
            label = "Info";
            PersonaRec* p =
                SubIdRequested() ? SubjectPersona() : nullptr;
            if (p) StopDriverName(*p, value);
            else value.Add("Open");
            break;
        }
        default:
            break;
    }
}
void PedMenuActivateRow(int32_t row) {
    switch (row) {
        case 0: {
            Ped ped = 0;
            const bool ready = PlayerReady(ped);
            StopRequestIdCore(StopPedContext(ped, ready),
                              "Request ID - stand by the driver");
            break;
        }
        case 1: StopAskQuestion(); break;
        case 2:
            // The Questions subpage (section 26 amendment):
            // the same page the Traffic Stop menu opens — the
            // return target is recorded so its B walks back
            // HERE, onto this row (MenuTick's page-23
            // intercept).
            g_menu.qReturnPage = 4;
            g_menu.qReturnRow = 2;
            g_menu.page = 23;
            g_menu.row = 0;
            break;
        case 3: StopFrisk(); break;
        case 4:
            // The Tests subpage (the same entry pattern as the
            // traffic stop menu's Driver row).
            g_menu.page = 8;
            g_menu.row = 0;
            break;
        case 5:
            // The Custody subpage (CUSTODY.md): Detain/Arrest
            // and the whole post-cuff pipeline. Inert under a
            // read-only bind (2026-10-21): a claim would steal
            // the ped from the system that owns him — refuse
            // with the owner named, in the feed and the log.
            if (ContactSubjectOwned()) {
                StrBuf msg;
                msg.Add("Custody - ");
                msg.Add(ContactOwnerName(SubjectPed()));
                msg.Add(" owns this ped");
                Notify(msg.buf);
                StrBuf line;
                line.Add("custody entry inert owner=");
                line.Add(ContactOwnerName(SubjectPed()));
                StopLogCp(line.buf);
                break;
            }
            g_menu.page = 14;
            g_menu.row = 0;
            break;
        case 6:
            // The Info subpage (the section 18 amendment,
            // the Vehicle -> Search entry pattern): the
            // readouts' own page inside the Stop The Ped
            // menu. B from it closes, LB/RB cycle the family
            // — page 12's behaviour, mirrored verbatim.
            g_menu.page = 24;
            g_menu.row = 0;
            break;
        default: break;
    }
}
void PedMenuAdjustRow(int32_t row, int32_t dir) {
    if (row == 1)
        SubQuestionIdx() = (SubQuestionIdx() + dir + 3) % 3;
}
void PedMenuFooter(StrBuf& out) {
    if (g_contact.active && !g_contact.veh)
        out.Add("On foot - custody is on this menu");
    else if (g_contact.active)
        out.Add("Driver out - Let Go is on the Traffic Stop page");
    else
        out.Add("Driver out - end the stop from the Pullover page");
}

// ----- Ped Info subpage (page 24) ---------------------------------------------
// The seven driver readouts, moved off the ped page in the
// section 18 amendment (StarkillerVv, 2026-10-19: "Stop the
// ped should have its info page (like traffic stop) so the
// ped page is less crowded"): the one shared implementation
// (StopReadoutRow) all three pages render through — Driver /
// License / Wanted / Citations / Times Stopped / Insurance /
// Registration, all behind the same stop-scoped "Not
// requested" reveal, read off the stop's driver, his persona
// and the per-stop vehicle record roll exactly as the ped
// page rendered them. Read-only: no activate, no adjust
// (MenuTick gives the page no dispatch) — page 12's shape,
// one family over, mirrored verbatim: family 2 membership,
// the ped context gate, B closes, LB/RB cycle to it.
// X-13: the stop's latched occupants append one row each
// below the seven (StopReadoutRow's rows 7+).
constexpr int32_t kPedInfoRows = 7; // the driver readouts;
// X-13 appends one row per latched occupant of the stop
int32_t PedInfoRowCount() {
    return kPedInfoRows + StopOccupantRowCount();
}
void PedInfoRow(int32_t row, const char*& label, StrBuf& value) {
    StopReadoutRow(row, label, value);
}
void PedInfoFooter(StrBuf& out) {
    out.Add("Driver info - request ID to reveal the record");
}

// ----- Tests subpage (page 8) ---------------------------------------------------
// The Stop The Ped menu's second page (section 21): the two
// tests and the citation pair, moved off the ped page in the
// split. One combined subpage (not two) — four rows, and the
// pair belongs with the tests anyway: the DUI offences' "!"
// markers in the picker read the test results this page
// produces. The implementations are the single shared ones —
// the tests' cores (ped-context forms) and the offence /
// issue cores (ped forms) — and every press keeps the ped
// context gate, refusing exactly as it did from the main page.
constexpr int32_t kTestsMenuRows = 4;
bool TestsPageAvailable() { return StopPedPageAvailable(); }
int32_t TestsMenuRowCount() { return kTestsMenuRows; }
void TestsMenuRow(int32_t row, const char*& label, StrBuf& value) {
    switch (row) {
        case 0:
            label = "Breathalyzer";
            if (SubBreathDone()) StopBacText(SubImpairBac(), value);
            else value.Add("Test");
            break;
        case 1:
            label = "Drug Swab";
            value.Add(SubSwabDone()
                          ? (SubImpairDrugs() ? "Positive" : "Negative")
                          : "Test");
            break;
        case 2:
            StopOffenceRow(label, value);
            break;
        case 3:
            StopIssueTicketRow(label, value);
            break;
        default:
            break;
    }
}
void TestsMenuActivateRow(int32_t row) {
    switch (row) {
        case 0: StopBreathalyzer(); break;
        case 1: StopDrugSwab(); break;
        case 2: StopToggleOffencePed(); break;
        case 3: StopIssueTicketPed(); break;
        default: break;
    }
}
void TestsMenuAdjustRow(int32_t row, int32_t dir) {
    if (row == 2) StopOffenceCycle(dir);
}
void TestsMenuFooter(StrBuf& out) {
    out.Add("Tests and citation - at the driver");
}

void PulloverTick() {
    // The blip graveyard's janitor (section 23 addendum):
    // cadence-gated inside, a no-op while every slot is empty.
    BlipGraveyardTick();
    // The Ask Questions feed queue (section 26 addendum): one
    // queued conversation line posts per frame, so no two
    // Q&A lines ever share a frame.
    StopAskFeedTick();
    ProbeStopNatives();
    Pullover& s = g_stop;
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    const int32_t now = MISC::GET_GAME_TIMER();
    // The vehicle services' tick (section 20): runs in every
    // phase — a departing responder finishes its despawn after
    // the stop that called it has already ended.
    StopServiceTick(ped, ready, now);
    // The standalone vehicle arm (section 20 addendum): runs in
    // every phase too — the decoupled combo is live with no
    // stop in the world. It stands down for the stop contexts
    // itself, so running ahead of the phase machinery costs the
    // coupled paths nothing.
    StopVehicleSoloTick(ped, ready);
    // The contact tick (the doctrine, 2026-10-19): the same
    // every-phase placement — binding supervision, the
    // order-out menu switch, the contact arm's resolution and
    // first-contact acquisition all live with no stop in the
    // world; mid-stop it stands down after supervision.
    ContactTick(ped, ready);
    // The ID card's face (2026-11-15): the same every-phase
    // placement — wants the current subject's headshot while
    // his ID is unrequested, so the shot is ready when
    // Request ID is pressed; stands down (and releases) with
    // no subject. Defined with the ID card block above.
    IdCardFaceTick();
    // The scenario machines (pullover.cpp section 15): the
    // same every-phase placement — the shoot-then-flee
    // sequence outlives its stop by design, the aim standoff
    // lives inside one.
    StopScenarioTick(ped, ready, now);
    // Batch 2 (BF2, B-4): the scenario roll's new trigger —
    // the roll is pending from the arrival and runs on the
    // first tick the officer reaches the window on foot
    // (StopWalkupContext: phase 2, driver seated, officer
    // on foot within kWalkupRange). The wanted driver flees
    // in front of the officer, not at the park. A stop that
    // never gets a walk-up ends unrolled; the roll's own
    // custody guard clears a pending roll whose driver was
    // claimed meanwhile.
    if (s.scenarioPending) {
        if (CustodyHasEntry(s.driver)) {
            s.scenarioPending = false;
        } else if (StopWalkupContext(ped, ready)) {
            s.scenarioPending = false;
            (void)StopScenarioRoll();
        }
    }
    // Batch 2 (BF2, B-15/B-5): the walk-back and seize
    // machines outlive their stop by design — the same
    // every-phase placement as the scenario machines above.
    StopWalkBackTick(now);
    StopSeizeTick(now);
    if (s.phase == 0) {
        // Idle: sticky targeting + the initiation window (LSPDFR's
        // gesture, the original's AUTO_PULLOVER). Context gates, as
        // before: on duty, the player driving, in a DLS-configured
        // (police) vehicle, menu closed, LB free (LB
        // chords belong to the menu) — and the siren must be
        // SOUNDING (the universal gate, 2026-11-13, his order: the
        // per-stage pullover= permission is deleted whole; the
        // rule he settled for DLS-Off — a stop starts only while
        // the siren sounds, muted never starts one — now governs
        // both DLS modes; the stage a config authors pullover=
        // on or off changes nothing). The gate is
        // sampled here and nowhere else: while the siren is not
        // sounding a horn tap or siren blip opens no window and
        // latches nothing (the
        // gesture is consumed by the edge tracking above, so it
        // cannot carry over when the sound comes up), and nothing in the
        // running stop ever reads the stage — cycling mid-stop,
        // even to 0, cannot end or degrade it (section 13).
        if (!ready) {
            s.prevSiren = false;
            return;
        }
        Vehicle cur = 0;
        bool driving = false;
        if (g_p2n.vehIn) {
            cur = PED::GET_VEHICLE_PED_IS_IN(ped, false);
            if (cur && g_p2n.seatPed)
                driving =
                    VEHICLE::GET_PED_IN_VEHICLE_SEAT(cur, -1, false) == ped;
        }
        // The gate's siren state (DlsSirenGateState): the
        // SOUNDING state in both DLS modes — system on AND
        // audio on (2026-11-13: the DLS-Off read universal;
        // before, On read the yield-masked effective state).
        // The blip edge is the sounding rising edge, and a
        // muted car never raises one.
        const bool sirenNow =
            driving && g_sn.sirenOn &&
            DlsSirenGateState(cur,
                              VEHICLE::IS_VEHICLE_SIREN_ON(cur),
                              g_sn.sirenAudioOn &&
                                  VEHICLE::IS_VEHICLE_SIREN_AUDIO_ON(
                                      cur));
        const bool sirenEdge = sirenNow && !s.prevSiren;
        s.prevSiren = sirenNow;
        const bool ctx = driving && g_core.onDuty &&
                         !g_menu.open &&
                         !CtrlDown(kCtrlLb) &&
                         g_dls.veh == cur && g_dls.cfg &&
                         !CalloutEnRoute() && // pullover block
                                              // (2026-11-15, his
                                              // order): no stop
                                              // starts while a
                                              // dispatch callout
                                              // is live and
                                              // unarrived — the
                                              // officer is
                                              // driving to it.
                                              // The block lifts
                                              // at the arrive
                                              // latch; a stop
                                              // already live is
                                              // untouched, and a
                                              // gesture during
                                              // the block opens
                                              // nothing (the
                                              // window is
                                              // cleared below,
                                              // and the edge
                                              // above is
                                              // consumed)
                         sirenNow && // the universal sounding
                                     // gate (2026-11-13, his
                                     // order): a stop starts only
                                     // while the siren SOUNDS —
                                     // engaged and not muted —
                                     // in both DLS modes; the
                                     // per-stage pullover=
                                     // permission that stood here
                                     // is deleted. The term is the
                                     // state itself, so a window
                                     // cannot outlive the sound,
                                     // and a muted car fails here
                                     // silently.
                         g_sn.park && g_sn.closestVeh; // fail closed
        if (!ctx) {
            s.windowUntil = 0; // a gesture never outlives its context
            return;
        }
        // Sticky targeting: the fan re-runs on a cadence, not just
        // on the gesture's own tick — the first build sampled once,
        // at the gesture, and a dead-ahead car could fall between
        // probes or lose a per-probe race on exactly that tick
        // ("not every time the light is on it pulls over",
        // hardware 2026-10-18). The last valid target is held
        // through brief probe gaps (the grace) before it drops;
        // pickups and drops land in stations.txt.
        if (now - s.acquireAt >= 0) {
            s.acquireAt = now + kStopAcquireMs;
            Ped fd = 0;
            // Radar link (RADAR-ALPR.md): a vehicle the radar
            // flagged for overspeed is preferred as this sweep's
            // target when it passes the ordinary candidate test —
            // the stop itself is unchanged (same latch, same
            // sounding gate); the radar only nominates.
            Vehicle found = 0;
            const Vehicle flagV = ToolsFlaggedVehicle();
            if (flagV) {
                Ped fdrv = 0;
                float fdist = 0.0f;
                if (StopCandidate(cur, ped, flagV, fdrv, fdist)) {
                    found = flagV;
                    fd = fdrv;
                }
            }
            if (!found) found = StopAcquire(cur, ped, fd);
            if (found) {
                if (found != s.targetVeh) {
                    const uint32_t fm =
                        uint32_t(ENTITY::GET_ENTITY_MODEL(found));
                    s.targetName = VehicleModelKey(fm);
                    s.targetModel = fm;
                    StopLogAcquire(s.targetName, fm);
                }
                s.targetVeh = found;
                s.targetAt = now;
            } else if (s.targetVeh &&
                       now - s.targetAt > kStopTargetGraceMs) {
                StopLogLost(s.targetName, s.targetModel);
                s.targetVeh = 0;
                s.targetName = nullptr;
                s.targetModel = 0;
            }
        }
        // The gesture — a horn tap, or the siren blipping on —
        // opens the window; the first valid in-cone target inside
        // it starts the stop, using the held sticky target
        // revalidated on the latch tick, so the gesture can't be
        // lost to a one-tick probe miss anymore. Lights or siren
        // alone never start anything: no window, no stop. Inside
        // the post-stop lockout (§11) the baseline and the
        // targeting above keep tracking, but gestures open
        // nothing and nothing latches: plugin-authored siren
        // edges never initiate.
        const bool horn = StopHornJust();
        const bool lockedOut = now < s.lockoutUntil;
        bool gestureTick = false;
        if (!lockedOut && (horn || sirenEdge)) {
            s.windowUntil = now + kStopWindowMs;
            s.windowVia = horn ? 1 : 2;
            gestureTick = true;
        }
        if (!lockedOut && s.windowUntil && now < s.windowUntil &&
            s.targetVeh) {
            Ped vd = 0;
            float vdD = 0.0f;
            if (StopCandidate(cur, ped, s.targetVeh, vd, vdD)) {
                const char* via = gestureTick
                                      ? (s.windowVia == 1 ? "horn"
                                                          : "blip")
                                      : "window";
                StopBegin(s.targetVeh, vd, cur, via);
            }
        }
        return;
    }
    // ---- an active stop ----
    const bool vehOk = s.veh && ENTITY::DOES_ENTITY_EXIST(s.veh);
    const bool drvOk = s.driver && ENTITY::DOES_ENTITY_EXIST(s.driver) &&
                       !ENTITY::IS_ENTITY_DEAD(s.driver, true);
    if (!vehOk || !drvOk) { // target lost: end + restore, marker gone
        // SF-5 (stops audit F-3): death is not loss. drvOk
        // folds existence and !IS_ENTITY_DEAD into one bool,
        // so a driver killed mid-stop ended under the same
        // ending, the same stats bucket and the same silence
        // as a despawn — the class of mislabel the end-reason
        // programme exists to remove. Split the trigger at
        // this call site: a driver who EXISTS and is DEAD
        // names his own cause in the log and the feed before
        // the same StopEnd(kStopLost). No enum change, no EV
        // contract change — "lost" remains the machinery's
        // word for "the stop's subject is gone"; the log now
        // says why.
        if (s.driver && ENTITY::DOES_ENTITY_EXIST(s.driver) &&
            ENTITY::IS_ENTITY_DEAD(s.driver, true)) {
            StopLogCp("stop end cause: driver dead");
            Notify("Driver deceased");
        }
        StopEnd(kStopLost);
        return;
    }
    if (!g_core.onDuty) { // duty dropped mid-stop: same cleanup
        StopEnd(kStopDuty);
        return;
    }
    // The original's re-seat: if the driver somehow left the car
    // (a collision can eject him), put him back — the stop's driver
    // stays in the car. Suspended while he is ordered out
    // (section 18): leaving the car is then the point, and the
    // guard must not fight the leave task or warp him back in.
    // SF-6 (stops audit F-12): suspended while custody claims
    // him, too — this was the only custody-blind release leg
    // in the supervision pass (the scenario hook, the
    // order-out passenger loop and the custody page all test
    // CustodyHasEntry); one tick of seat-fight against the
    // custody claim is the exposure it closes.
    if (!s.orderedOut && !CustodyHasEntry(s.driver) &&
        g_p2n.seatPed &&
        VEHICLE::GET_PED_IN_VEHICLE_SEAT(s.veh, -1, false) != s.driver &&
        g_p2n.warpPed)
        PED::SET_PED_INTO_VEHICLE(s.driver, s.veh, -1);
    // The officer's lighting is never written by the stop (§14
    // doctrine): there is no grace window, nothing is held, and
    // the siren-off cancel below only READS the state. The stage
    // is likewise never the stop's: from the first tick the
    // D-pad is the player's.
    const bool officerOk = s.officerVeh &&
                           ENTITY::DOES_ENTITY_EXIST(s.officerVeh);
    // Siren-off cancel, armed + debounced (§10's discipline on
    // §14's doctrine): sampled at the supervision cadence from
    // StopBegin onward. An on-sample latches the observed-on
    // flag and clears the off count — the latch is what a later
    // off is judged against, and a mid-stop turn-on latches it
    // exactly like a siren that was already on at the start.
    // Inside the post-latch arm delay (kStopCancelArmMs) the
    // cancel cannot fire and an off-sample clears the latch
    // instead: the initiation blip is two L3 presses — on, then
    // off — and the stop latches between them; with nothing held
    // or repaired, that second press turns his siren off and it
    // STAYS off, as the running baseline rather than a deliberate
    // act — the stop holds with the siren off until he turns it
    // on and off again. After the delay, the SECOND consecutive
    // off sample against a latched on ends the stop — a
    // deliberate L3-off lands after ~a beat; a single-sample
    // flicker never fires. This reads the siren STATE only:
    // cycling the DLS stage, even to 0, never ends a stop
    // (stage != siren — his report distinguishes them). The
    // read is the PLAIN native state in both DLS modes (DLS
    // Off since 2026-11-01; DLS On since the yield=
    // retirement, 2026-11-13): the yield-masked EFFECTIVE
    // state that used to sit here (2026-10-25, corrected §2
    // semantics — under a siren="off" stage latch the stage
    // declared has_siren_on off, so the sample read off) is
    // deleted with DlsSirenEffectiveOn. A stage's mute or
    // its bundle yield presentation no longer reads as off
    // at this sample, so cycling onto an Off stage mid-stop
    // no longer ends the stop — only the siren system
    // actually switching off does.
    if (now - s.sirenCheckAt >= 0) {
        s.sirenCheckAt = now + kStopSuperviseMs;
        // The sample is the system on/off, nothing else —
        // lights switched off ends the stop; a mute (audio
        // off, the system still on) does not.
        const bool sirenNative = officerOk && g_sn.sirenOn &&
                                 VEHICLE::IS_VEHICLE_SIREN_ON(
                                     s.officerVeh);
        const bool sirenOn = sirenNative;
        if (sirenOn) {
            s.sirenSeenOn = true;
            s.sirenOffChecks = 0;
        } else if (now - s.startedAt < kStopCancelArmMs) {
            s.sirenSeenOn = false; // the blip's tail is the baseline
            s.sirenOffChecks = 0;
        } else if (s.sirenSeenOn &&
                   ++s.sirenOffChecks >= kStopSirenOffChecks) {
            StopEnd(kStopSirenOff);
            return;
        }
    }
    StopDrawMarker();
    float playerDist = 0.0f;
    if (ready) {
        const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(s.veh, false);
        playerDist = StopDist2D(pp, vp);
    }
    // The Custom Pullover layer's tick (section 12): placement,
    // mimic, hold-horn, follow supervision. It may move the stop
    // between its phases (a reposition, a follow endpoint) but it
    // never ends one — the branches below run on the state it
    // leaves.
    StopCpTick(ped, ready, now);
    // The walk-up interaction (section 17): the at-the-window
    // prompt and the D-pad Right menu open. Pure UI over the
    // stopped hold — it reads the stop, never moves it.
    StopWalkupTick(ped, ready);
    // The Stop The Ped interaction (section 18): the same pair
    // for the driver OUT of the car. The two contexts are
    // mutually exclusive by his seat state, so at most one of
    // the two ticks can act on a given frame.
    StopPedTick(ped, ready);
    // The vehicle context menu (section 20): the combo window's
    // resolution (and the section 25 punch suppression), after
    // both plain openers' ticks — it resolves what they armed.
    // (Its standing prompt is gone — section 25.)
    StopVehicleTick(ped, ready);
    if (s.phase == 1) {
        if (ready && playerDist > kStopAbandonMoving) {
            StopEnd(kStopAbandoned);
            return;
        }
        // Follow driving owns the car: parking supervision is
        // suspended while the target follows — the follow
        // endpoint re-enters parking through StopEnterParking.
        if (s.cpMode == kCpModeFollow && s.followState == 0) return;
        if (now - s.superviseAt < kStopSuperviseMs) return;
        s.superviseAt = now;
        const float spd = ENTITY::GET_ENTITY_SPEED(s.veh);
        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(s.veh, false);
        const float d =
            StopDist2D(vp, MakeVec(s.parkX, s.parkY, s.parkZ));
        // Arrival: the car has come to rest under the park task and
        // stayed there (~1 s of stillness, and never in the first
        // 2 s — a target caught at a red light must get its chance
        // to actually park).
        if (spd < 0.5f) {
            // The marker kind is judged against its point
            // (section 22): stillness short of it is a task
            // that gave up, not an arrival — the checks don't
            // count, and the no-progress machinery below gets
            // its say (one re-drive, then the timeout settles
            // the car where it sits). Every other kind keeps
            // the hint semantics: rest under the park task IS
            // the arrival.
            if (s.parkKind == kParkMarker && d > kMarkerArriveDist)
                s.stillChecks = 0;
            else if (++s.stillChecks >= 2 && now - s.parkAt > 2000) {
                StopArrived();
                return;
            }
        } else {
            s.stillChecks = 0;
        }
        // Supervision (LSPDFR): progressing = closing on the park
        // point or plainly moving; a driver doing neither after 6 s
        // on this tasking is "not parking" — re-task him ONCE with a
        // fresh point; a second failure forces the stop.
        const bool progressing = (s.lastDistToPark - d) > 0.75f ||
                                 spd >= 1.0f;
        s.lastDistToPark = d;
        if (now - s.taskedAt > kStopRetaskMs && !progressing &&
            d > 8.0f) {
            if (!s.retasked) {
                s.retasked = true;
                StopReissuePark();
            } else {
                StopHardStop();
                return;
            }
        }
        if (now - s.parkAt > kStopTimeoutMs) {
            StopHardStop();
            return;
        }
    } else {
        // Stopped hold (the original's stage 3 pattern): forward
        // speed pinned every tick, TEMPACT_WAIT refreshed — the car
        // stays parked with the driver in it until let-go. Skipped
        // while a Custom Pullover driving mode owns the car
        // (follow driving, mimic) — the original's own gate: its
        // stopped glue ran only when neither CP mode was on.
        // FIX11: also skipped while a red-light run maneuver is
        // live (s.hornRunUntil) — the hold's speed pin and task
        // refresh would fight the GO_FORWARD temp action.
        const bool cpDriving =
            (s.cpMode == kCpModeFollow && s.followState == 0) ||
            s.cpMode == kCpModeMimic;
        const bool hornRunning =
            s.hornRunUntil != 0 && now < s.hornRunUntil;
        if (!cpDriving && !hornRunning) {
            if (g_sn.fwdSpeed)
                VEHICLE::SET_VEHICLE_FORWARD_SPEED(s.veh, 0.0f);
            if (now - s.holdAt >= 2000) {
                s.holdAt = now;
                if (s.orderedOut) {
                    // The hold's ped form (section 18): the car
                    // stays pinned by the speed write above, but
                    // the driver is on foot — no vehicle temp
                    // action for him. Once he is physically out,
                    // a stand-still on the hold cadence keeps him
                    // standing where he got out (the original's
                    // own ped hold: TASK_STAND_STILL at 999999,
                    // traffic.sc's STP arrest). While he is still
                    // exiting, neither fires: the leave task owns
                    // him until he is out.
                    // A live standoff (section 15) stands this
                    // refresh down as well: the standoff tick
                    // owns the driver's aim task, and a
                    // stand-still re-issue would overwrite it.
                    if (g_sn.standStill && g_p2n.inAnyVeh &&
                        !PED::IS_PED_IN_ANY_VEHICLE(s.driver, false) &&
                        !CustodyPedBusy(s.driver) &&
                        !StopStandoffActive())
                        TASK::TASK_STAND_STILL(s.driver, 999999);
                    // Batch 2 (BF2, B-5): the ped-form hold
                    // stand-stills the outed occupants too —
                    // one stand-still per man on foot, on the
                    // same cadence. Skipped while the felony
                    // stop owns the occupants, and for an
                    // occupant custody already claims.
                    if (g_sn.standStill && !BackupFelonyActive()) {
                        for (int32_t i = 0; i < s.occupantCount;
                             ++i) {
                            const Ped occ = s.occupantPed[i];
                            if (!occ ||
                                !ENTITY::DOES_ENTITY_EXIST(occ))
                                continue;
                            if (CustodyHasEntry(occ)) continue;
                            if (g_p2n.inAnyVeh &&
                                !PED::IS_PED_IN_ANY_VEHICLE(occ,
                                                           false))
                                TASK::TASK_STAND_STILL(occ, 999999);
                        }
                    }
                } else {
                    // Batch 2 (BF2, B-16): the seated hold
                    // tasks the driver the way the arrivals do
                    // now — the seated idle anim first, the
                    // temp-action wait only when no anim can
                    // play.
                    StopSeatedHoldTask(s.driver, s.veh);
                    // Batch 2 (BF2, B-5): the hold refreshes
                    // each still-seated latched passenger's
                    // wait on the same 2 s cadence. Skipped
                    // while the felony stop owns the occupants,
                    // and for an occupant custody claims.
                    if (g_sn.tempAct && !BackupFelonyActive()) {
                        for (int32_t i = 0; i < s.occupantCount;
                             ++i) {
                            const Ped occ = s.occupantPed[i];
                            if (!occ ||
                                !ENTITY::DOES_ENTITY_EXIST(occ))
                                continue;
                            if (CustodyHasEntry(occ)) continue;
                            if (g_p2n.inAnyVeh &&
                                PED::IS_PED_IN_ANY_VEHICLE(occ,
                                                           false))
                                TASK::TASK_VEHICLE_TEMP_ACTION(
                                    occ, s.veh, kTempActWait, 10000);
                        }
                    }
                }
            }
        }
        if (ready && playerDist > kStopAbandonStopped) {
            // EXTFIX-B6: judge a mimic stop on the distance
            // AFTER the CP tick — its catch-up (StopCpTick,
            // above) may have closed the separation this very
            // frame, and the tick-top measurement predates the
            // relocation. A mimic car still beyond the distance
            // after the catch-up attempt abandons exactly as
            // shipped; every other mode keeps the tick-top
            // measurement untouched.
            if (s.cpMode == kCpModeMimic) {
                const Vector3 pp2 =
                    ENTITY::GET_ENTITY_COORDS(ped, false);
                const Vector3 vp2 =
                    ENTITY::GET_ENTITY_COORDS(s.veh, false);
                playerDist = StopDist2D(pp2, vp2);
            }
            if (playerDist > kStopAbandonStopped) {
                StopEnd(kStopAbandoned);
                return;
            }
        }
    }
    // The order-out menu switch (section 27, StarkillerVv
    // 2026-10-19: "When driver ordered out, switch to stop ped
    // menu"): on the rising edge of StopDriverOut — the stop
    // machine's own latch for the driver standing clear of the
    // car (the order given AND him physically out, never the
    // press alone, and never on a flee: a flee ends the stop
    // before this point or never raises the latch) — an OPEN
    // Traffic Stop menu (page 11, or the Questions subpage 23:
    // any family-5 page) becomes the Stop The Ped page IN
    // PLACE: same menu session, the direct page set the tree's
    // own subpage entries use, no close-and-reopen. A closed
    // menu stays closed — the switch never auto-opens; D-pad
    // Right at the ped opens the ped page manually, as before.
    // Placed after every StopEnd path above, so a stop that
    // ended this tick cannot switch.
    {
        const bool drvOut = s.phase == 2 && StopDriverOut();
        if (drvOut && !g_stopOutMenuPrev && g_menu.open &&
            MenuFamilyOf(g_menu.page) == 5) {
            g_menu.page = 4;
            g_menu.row = 0;
        }
        g_stopOutMenuPrev = drvOut;
    }
}

// ----- Traffic Policer (section 19) -----------------------------------------
// The third addon layer on the stop (StarkillerVv's pick,
// 2026-10-18: "Traffic Policer offences + tests"), on the
// proven core + walk-up + Stop The Ped stack. Three parts: the
// offence citation that replaces section 17's generic Ticket
// row, the vehicle record (insurance / registration) rolled
// with the driver's persona, and — by placement — the tests:
// Traffic Policer runs its breathalyzer and swab at the window
// too, but the panel's chrome math left them on the ped page
// only in this build (the page-pressure account is in
// PHASE3-PULLOVER.md section 19). Section 21's subpage split
// restored them at the window (the Driver subpage) on the same
// shared cores; the DUI offences below read the same
// stop-scoped test state whichever page ran the test.
//
// The offence table. Sources, mined before invented:
//   - LSPDFR 0.4.9 core (the decomp corpus): NO offence or
//     citation table exists in it — its Persona carries only a
//     Citations count. Nothing to take.
//   - The original the original LSPDNX: a citation is a flat $150
//     with no offences at all (LSPDNX_TRAFFIC_ISSUE_TICKET takes
//     a bare amount; its radar lock and ped ticket both use
//     150). That $150 is the scale anchor for the fines below.
//   - Traffic Policer (Albo1125): the reference SHAPE for the
//     set — speeding in tiers, red light, careless/reckless,
//     DUI alcohol/drugs, the licence family, no insurance,
//     expired registration, seatbelt, phone. Its own fines are
//     user-configured in its .ini, so none are quoted here; the
//     fines below are set on the original's $150 citation scale
//     by severity (minor ~$75-150, mid $200-400, serious
//     $500-750).
// Fines are citation data recorded against the driver — no
// wallet or money mechanics exist for peds on this stack.

// The per-stop vehicle record: insurance and registration,
// rolled ONCE — at the Request ID reveal (StopRequestIdCore
// calls this), the moment the stop learns them — so the
// readout rows and the record offences' detection read one
// truth, like impairment at the first test (section 18).
// Rates (v1 choice): insurance in force ~85%, registration in
// date ~90%, independent. Fail-safe matches the impairment
// roll: without the RNG probe the record reads clean.
void StopRollVehRecord() {
    if (SubVehRecRolled()) return;
    SubVehRecRolled() = true;
    SubVehInsValid() = true;
    SubVehRegValid() = true;
    // Records & Court agreement: if this car's plate already has
    // a computer record, the stop reads THAT truth — the stop
    // flow and the computer never disagree about the same car.
    // (A pure ped contact has no car: the roll is marked with
    // valid defaults so the machinery settles, and the readout
    // rows say "No vehicle" instead of reading them.)
    const Vehicle v = SubjectVeh();
    if (!v) return;
    if (RecVehicleAdoptFor(v, SubVehInsValid(), SubVehRegValid())) {
        // G-D1 stop binding (the rebind point the derivation
        // sweep named): a record created before this driver was
        // bound — ALPR or computer first contact on the parked
        // car — moves onto him here, ALPR state migrating
        // first. The paperwork truth above is untouched.
        char plate[16];
        if (VehPlateOf(v, plate, 16))
            VehRecBindSlotPersona(
                VehRecFindFor(
                    plate, uint32_t(ENTITY::GET_ENTITY_MODEL(v))),
                SubjectPersona(), true);
        return;
    }
    if (!g_sn.randomInt) return;
    SubVehInsValid() = MISC::GET_RANDOM_INT_IN_RANGE(0, 100) >= 15;
    SubVehRegValid() = MISC::GET_RANDOM_INT_IN_RANGE(0, 100) >= 10;
    RecVehiclePublishFor(v, SubVehInsValid(), SubVehRegValid());
    // The publish just created the record (the adopt above
    // missed): the same stop binding, on the fresh record.
    {
        char plate[16];
        if (VehPlateOf(v, plate, 16))
            VehRecBindSlotPersona(
                VehRecFindFor(
                    plate, uint32_t(ENTITY::GET_ENTITY_MODEL(v))),
                SubjectPersona(), true);
    }
}

// How an offence becomes known. Asserted offences are the
// officer's own observation and can always be added. Detected
// offences need their evidence in THIS stop (the check is
// StopOffenceDetected); adding one without it is refused with
// a feed line naming what is missing — no auto-issuing, ever:
// detection only marks the picker.
enum OffenceEvidence : int32_t {
    kOffAsserted = 0,     // the officer saw it: always addable
    kOffDuiAlcohol = 1,   // this stop's breathalyzer: over limit
    kOffDuiDrugs = 2,     // this stop's drug swab: positive
    kOffLicence = 3,      // the persona's licence state (ID in)
    kOffInsurance = 4,    // the vehicle record (ID in)
    kOffRegistration = 5, // the vehicle record (ID in)
    kOffFailToProvide = 6, // this stop's breath attempt was
                           // refused (the persona's trait)
};

struct OffenceDef {
    const char* name;    // picker form
    const char* logName; // stations.txt form (';'-joined)
    int32_t fine;        // dollars, on the original's $150 scale
    int32_t evidence;    // OffenceEvidence
    int32_t licenseA;    // kOffLicence only: a detecting state
    int32_t licenseB;    // ... or this one (-1 = none)
};
// The offence id IS the table index: it is the EV_OFFENCE
// journal value and the selection bitmask's bit.
constexpr OffenceDef kOffences[] = {
    // Asserted — the officer's observation.
    {"Speeding - Under 15 Over", "speed-under15", 100, kOffAsserted, -1, -1},
    {"Speeding - 15 to 30 Over", "speed-15-30", 200, kOffAsserted, -1, -1},
    {"Speeding - 30+ Over", "speed-30plus", 350, kOffAsserted, -1, -1},
    {"Running a Red Light", "red-light", 150, kOffAsserted, -1, -1},
    {"Careless Driving", "careless", 200, kOffAsserted, -1, -1},
    {"Reckless Driving", "reckless", 400, kOffAsserted, -1, -1},
    {"No Seatbelt", "seatbelt", 75, kOffAsserted, -1, -1},
    {"Using a Mobile Phone", "phone", 150, kOffAsserted, -1, -1},
    // Detected — the stop's own evidence.
    {"DUI - Alcohol", "dui-alcohol", 750, kOffDuiAlcohol, -1, -1},
    {"DUI - Drugs", "dui-drugs", 750, kOffDuiDrugs, -1, -1},
    // Licence states (api.h PF_LICENSE): 0 None and 1 Unlicensed
    // both mean he has no licence to drive on. State 5 (Revoked)
    // is the court's own write (RecProcessCase) and the readout
    // renders it — G-D3 (2026-11-14): it was the one state the
    // picker could never detect, so a revoked driver could
    // never be charged; its row sits with the licence states,
    // priced above Suspended as the heaviest of them (the
    // dataset carries it as a felony charge, revokeChance 100;
    // the citation it files is the pack's DWLS/R — see
    // kClOffenceCitation).
    {"Driving Unlicensed", "unlicensed", 300, kOffLicence, 1, 0},
    {"Expired Licence", "expired-licence", 150, kOffLicence, 2, -1},
    {"Driving While Suspended", "suspended", 500, kOffLicence, 4, -1},
    {"Driving While Revoked", "revoked", 750, kOffLicence, 5, -1},
    {"No Insurance", "no-insurance", 400, kOffInsurance, -1, -1},
    {"Expired Registration", "expired-reg", 150, kOffRegistration, -1, -1},
    // Fail-to-provide (his pick 2026-11-14, Traffic
    // Policer's offence): detected when this encounter's
    // breath attempt was refused. Appended LAST so every
    // shipped offence id (the journal value, the mask bit)
    // keeps its number. Priced at the dataset's own $1000 —
    // the pack carries the offence as misdemeanour CHARGE
    // 185, "(M)Failure/Refusing to Provide Blood or Breath
    // Sample"; the picker's currency is citations and the
    // citation table carries no fail-to-provide entry, so
    // the row files under the DUI citation 45 (the G-D3
    // Revoked shape) and the charge itself stays reachable
    // through CompuTeLink's File Charge.
    {"Fail to Provide Sample", "fail-provide", 1000, kOffFailToProvide, -1, -1},
};
constexpr int32_t kOffenceCount =
    int32_t(sizeof(kOffences) / sizeof(kOffences[0]));
constexpr int32_t kOffUnlicensed = 10; // the two-state licence row

// The licence leg's match, pure (G-D3): a licence state
// detects the row whose licenseA names it, or licenseB when
// the row carries a second state (the Unlicensed row's
// {1, 0}). Factored out of StopOffenceDetected so the boot
// battery can pin the whole state space — generation writes
// {2, 3, 4}, the court writes 5, ALPR migration can land
// 0/1 on a driver — against the table itself.
bool OffenceLicenceMatch(const OffenceDef& o, int32_t license) {
    return license == o.licenseA ||
           (o.licenseB >= 0 && license == o.licenseB);
}
// The offence table's boot pin (G-D3): the picker covers
// every licence state the world can present — above all 5
// (Revoked), the court's write, which no row detected
// before this pin's row existed — each licence row detects
// exactly its own states, and the Revoked row files under
// the pack's DWLS/R citation (kClOffenceCitation 44, the
// suspended/revoked citation — the same entry Suspended
// files under, the pack's own grouping).
bool StopOffencesSelfTest() {
    if (kOffenceCount != 17) return false;
    // Fail-to-provide (2026-11-14): the appended row carries
    // its own evidence kind and files under the DUI citation
    // (the citation table has no fail-to-provide entry; the
    // pack's own entry is charge 185 — see the row's note).
    {
        const int32_t ftp = kOffenceCount - 1;
        if (kOffences[ftp].evidence != kOffFailToProvide)
            return false;
        if (kClOffenceCitation[ftp] != 45) return false;
        if (kOffences[ftp].fine != 1000) return false;
    }
    int32_t revoked = -1;
    for (int32_t i = 0; i < kOffenceCount; ++i)
        if (kOffences[i].evidence == kOffLicence &&
            kOffences[i].licenseA == 5)
            revoked = i;
    if (revoked < 0) return false;
    if (!OffenceLicenceMatch(kOffences[revoked], 5)) return false;
    if (OffenceLicenceMatch(kOffences[revoked], 4)) return false;
    if (kClOffenceCitation[revoked] != 44) return false;
    // The neighbouring rows keep their exact states: no other
    // licence row may claim 5, and the shipped pairs stand.
    for (int32_t i = 0; i < kOffenceCount; ++i) {
        if (i == revoked || kOffences[i].evidence != kOffLicence)
            continue;
        if (OffenceLicenceMatch(kOffences[i], 5)) return false;
    }
    if (!OffenceLicenceMatch(kOffences[kOffUnlicensed], 0) ||
        !OffenceLicenceMatch(kOffences[kOffUnlicensed], 1) ||
        OffenceLicenceMatch(kOffences[kOffUnlicensed], 5))
        return false;
    return true;
}

bool StopOffenceDetected(int32_t id) {
    const OffenceDef& o = kOffences[id];
    switch (o.evidence) {
        case kOffDuiAlcohol:
            // A refused attempt produced NO reading — the
            // DUI row may not detect off a level the officer
            // never obtained; the refusal has its own row.
            return SubBreathDone() && !SubTestRefused() &&
                   SubImpairBac() >= 8;
        case kOffFailToProvide:
            return SubTestRefused();
        case kOffDuiDrugs:
            return SubSwabDone() && SubImpairDrugs();
        case kOffLicence: {
            if (!SubIdRequested()) return false;
            const PersonaRec* p = SubjectPersona();
            if (!p || !p->ready) return false;
            return OffenceLicenceMatch(o, p->license);
        }
        case kOffInsurance:
            return SubIdRequested() && SubVehRecRolled() &&
                   !SubVehInsValid();
        case kOffRegistration:
            return SubIdRequested() && SubVehRecRolled() &&
                   !SubVehRegValid();
        default:
            return false;
    }
}
int32_t StopOffenceSelectedCount() {
    int32_t n = 0;
    for (int32_t i = 0; i < kOffenceCount; ++i)
        if (SubOffenceMask() & (1u << i)) ++n;
    return n;
}
int32_t StopOffenceTotal() {
    int32_t total = 0;
    for (int32_t i = 0; i < kOffenceCount; ++i)
        if (SubOffenceMask() & (1u << i)) total += kOffences[i].fine;
    return total;
}
// The picker row, one rendering for both interaction pages:
// "* " marks an offence already on the citation, " !" marks
// one this stop's evidence has detected.
void StopOffenceRow(const char*& label, StrBuf& value) {
    label = "Offence";
    int32_t id = SubOffenceIdx();
    if (id < 0 || id >= kOffenceCount) id = 0;
    const OffenceDef& o = kOffences[id];
    if (SubOffenceMask() & (1u << id)) value.Add("* ");
    value.Add(o.name);
    value.Add(" $");
    value.Num(o.fine);
    if (o.evidence != kOffAsserted && StopOffenceDetected(id))
        value.Add(" !");
}
void StopIssueTicketRow(const char*& label, StrBuf& value) {
    label = "Issue Ticket";
    if (SubTicketIssued()) {
        value.Add("Issued");
    } else if (!SubOffenceMask()) {
        value.Add("Select offences");
    } else {
        value.Add("$");
        value.Num(StopOffenceTotal());
        const int32_t n = StopOffenceSelectedCount();
        if (n > 1) {
            value.Add(" (");
            value.Num(n);
            value.Add(")");
        }
    }
}
void StopOffenceCycle(int32_t dir) {
    SubOffenceIdx() =
        (SubOffenceIdx() + dir + kOffenceCount) % kOffenceCount;
}
// Toggle the picker's current offence onto (or off) this stop's
// citation. ONE core for both pages (the callers pass their own
// context verdict and refusal line, the section 17/18 pattern).
// Removing a selected offence is always allowed; adding a
// detected-family offence needs its evidence in this stop.
void StopToggleOffenceCore(bool contextOk, const char* refuseLine) {
    if (!contextOk) {
        Notify(refuseLine);
        return;
    }
    if (SubTicketIssued()) {
        Notify("Citation already issued this stop");
        return;
    }
    int32_t id = SubOffenceIdx();
    if (id < 0 || id >= kOffenceCount) id = 0;
    const OffenceDef& o = kOffences[id];
    const uint32_t bit = 1u << id;
    if (SubOffenceMask() & bit) {
        SubOffenceMask() &= ~bit;
        return;
    }
    if (o.evidence != kOffAsserted && !StopOffenceDetected(id)) {
        StrBuf m;
        switch (o.evidence) {
            case kOffDuiAlcohol:
                Notify(SubBreathDone()
                           ? "DUI - Alcohol - not over the limit"
                           : "DUI - Alcohol - run a breathalyzer first");
                return;
            case kOffDuiDrugs:
                Notify(SubSwabDone()
                           ? "DUI - Drugs - swab was negative"
                           : "DUI - Drugs - run a drug swab first");
                return;
            case kOffLicence:
                if (!SubIdRequested()) {
                    Notify("Request ID first");
                    return;
                }
                m.Add(o.name);
                m.Add(" - not on his licence");
                Notify(m.buf);
                return;
            case kOffInsurance:
                if (!SubIdRequested()) {
                    Notify("Request ID first");
                    return;
                }
                Notify("No Insurance - record shows cover");
                return;
            default: // kOffRegistration
                if (!SubIdRequested()) {
                    Notify("Request ID first");
                    return;
                }
                Notify("Expired Registration - record in date");
                return;
        }
    }
    SubOffenceMask() |= bit;
}
// The confirmation class of a ticket, from its tally alone
// (G-09): every selected offence filed, some, or none. Filed
// can never exceed selected — each offence bit files at most
// once — but an out-of-range tally classifies as None rather
// than claiming a success that did not happen.
int32_t StopTicketClassify(int32_t selectedCount, int32_t filedCount) {
    if (filedCount <= 0 || filedCount > selectedCount)
        return kStopTicketNone;
    if (filedCount == selectedCount) return kStopTicketAll;
    return kStopTicketPartial;
}
// Issue the citation: ONE ticket per stop however many
// offences it carries (section 17's ticketIssued guard is the
// same state) — but the persona's Citations counter counts
// durable filings, not the ticket (G-09 Option 1a): each
// selected offence files its own case, RecFileCitation
// re-syncs the counter from the durable count on every
// success, and this function never increments it. In order:
// file per offence, tallying what landed -> spend the ticket
// ONLY if something filed (SF-3) -> EV_TICKET and one
// EV_OFFENCE per FILED offence -> the feed line, reporting
// what actually filed -> the stations.txt line with the same
// filed values. On a partial filing the selection clears and
// the picker is spent (re-issue would double-file the landed
// offences); on a fully-refused filing nothing is spent and
// the selection stands, so the officer can retry after
// making docket room.
void StopIssueTicketCore(bool contextOk, const char* refuseLine) {
    if (!contextOk) {
        Notify(refuseLine);
        return;
    }
    if (!SubIdRequested()) {
        Notify("Request ID first");
        return;
    }
    if (SubTicketIssued()) {
        Notify("Citation already issued this stop");
        return;
    }
    if (!SubOffenceMask()) {
        Notify("Select an offence first");
        return;
    }
    PersonaRec* p = SubjectPersona();
    if (!p) {
        Notify("No driver record to cite");
        return;
    }
    const int32_t count = StopOffenceSelectedCount();
    // Records & Court: the citation also lands in the durable
    // backend — one pending court case per selected offence,
    // filed under the offence's mapped Lucianboi citation at
    // the offence's own fine (COMPULITE.md, the section 19
    // mapping). G-09 Option 1a: only filings that land are
    // tallied, and the tally feeds the feed line and the log
    // below — never the counter, which the callee's re-sync
    // maintains from the durable count on each success. A
    // filing can refuse (seed 0, docket or person store full);
    // the tally is how the stop learns that it did.
    // SF-3 (stops audit F-1 + F-16): the ticket used to be
    // spent HERE, before the loop — a fully-refused filing
    // consumed the encounter's only citation under a feed
    // line that honestly said "No citations filed", and the
    // EV_OFFENCE loop below iterated the SELECTED mask, so
    // the journal claimed offences the docket never took.
    // PC's model cannot produce either shape: the count and
    // the ticket action are the same act (T-4). Now the loop
    // collects the FILED set, and everything downstream —
    // the spend, EV_TICKET, the EV_OFFENCE loop, the spent
    // selection — keys on what actually filed.
    int32_t filedCount = 0;
    int32_t filedTotal = 0;
    uint32_t filedMask = 0;
    char names[kStopLogLineCap];
    int nlen = 0;
    names[0] = '\0';
    for (int32_t i = 0; i < kOffenceCount; ++i) {
        if (!(SubOffenceMask() & (1u << i))) continue;
        if (!RecFileCitation(p->seed, kClOffenceCitation[i],
                             kOffences[i].fine))
            continue;
        ++filedCount;
        filedTotal += kOffences[i].fine;
        filedMask |= (1u << i);
        if (nlen) LogCat(names, nlen, kStopLogLineCap, ";");
        LogCat(names, nlen, kStopLogLineCap, kOffences[i].logName);
    }
    if (filedCount > 0) {
        SubTicketIssued() = true;
        PushEvent(LxApi::EV_TICKET, int32_t(SubjectPed()),
                  SubjectPersonaSlot());
        for (int32_t i = 0; i < kOffenceCount; ++i)
            if (filedMask & (1u << i))
                PushEvent(LxApi::EV_OFFENCE, i,
                          int32_t(SubjectPed()));
        SubOffenceMask() = 0; // the selection is spent with
                              // the citation
    }
    // filedCount == 0: nothing is spent, no event fires, and
    // the selection stands — "No citations filed" (below) is
    // now a retryable refusal, not a consumed encounter. All
    // three ticketIssued readers (the issue guard, the toggle
    // guard, the row label) behave identically or better
    // under this gate (TS-P4 V-9). The seam is shared
    // stop/contact, so the contact ticket's identical shape
    // is fixed by the same pass.
    StrBuf m;
    switch (StopTicketClassify(count, filedCount)) {
        case kStopTicketAll:
            m.Add("Citation issued - $");
            m.Num(filedTotal);
            break;
        case kStopTicketPartial:
            m.Add("Citations filed: ");
            m.Num(filedCount);
            m.Add(" of ");
            m.Num(count);
            m.Add(" - $");
            m.Num(filedTotal);
            break;
        default: // kStopTicketNone
            m.Add("No citations filed");
            break;
    }
    Notify(m.buf);
    const uint32_t model = SubjectLogModel();
    StopLogTicket(model ? VehicleModelKey(model) : nullptr, model,
                  p->citations, filedCount, filedTotal, names);
}
// The two pages' forms: the window pair (Pullover page) and the
// ped pair (Stop The Ped page) — same cores, own contexts.
void StopToggleOffence() {
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    StopToggleOffenceCore(StopWalkupGate(ped, ready),
                          "Offence - step to the driver's window");
}
void StopIssueTicket() {
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    StopIssueTicketCore(StopWalkupGate(ped, ready),
                        "Ticket - step to the driver's window");
}
void StopToggleOffencePed() {
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    StopToggleOffenceCore(StopPedContext(ped, ready),
                          "Offence - stand by the driver");
}
void StopIssueTicketPed() {
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    StopIssueTicketCore(StopPedContext(ped, ready),
                        "Ticket - stand by the driver");
}

// ----- Vehicle context menu (section 20) ------------------------------------
// Stop The Ped's vehicle context menu (StarkillerVv's spec from
// his STP v4.8.1.0 reference, 2026-10-18): standing by the stop
// car, D-pad Right + A opens a Vehicle page whose entries are
// STP's own — Search The Vehicle, Request Tow Service, Call
// Vehicle Insurance. (STP's other two entries, Slow Down
// Traffic / Stop Traffic, are parked at his word the same day:
// the same open native problem as traffic yielding — no local
// traffic-control mechanism is verified on this port, and this
// menu ships no dead rows.)
//
// The combo problem: at the car, the plain Right openers
// (sections 17/18) overlap the zone spatially — the window is
// part of the car. So inside the zone a Right press ARMS a
// 250 ms combo window instead of opening (the plain ticks do
// this — they consult StopNearStopCar before firing): A inside
// the window opens the Vehicle page and the plain opener never
// fires; the window's lapse fires the deferred plain opener.
// The ~250 ms defer on the plain openers near the car is
// deliberate — it is the price of the combo, paid only inside
// the zone; outside it the openers are instant, byte-for-byte
// as sections 17/18 built them. DoorLock yields over the arm
// window via StopRightArmHolds, as over the other contexts.
//
// Search The Vehicle opens the compartment sub-page: five
// areas, each its own search with its own outcome — section
// 18's single whole-car search (its ped-page row, its near-car
// gate, its one outcome) is superseded by this menu; the gate
// moved into StopSearchContext below and the finds draw from
// section 18's item table.
//
// Tow and insurance are real services on the garage's
// staged-load discipline: a responder (towtruck / flatbed, one
// driver) spawns ~70 m behind the stop car, drives to a point
// behind it, pauses, and takes the car — the towtruck by a real
// ATTACH_VEHICLE_TO_TOW_TRUCK on MG's shipped arguments, the
// flatbed "loaded" (deleted in place; see the handover) — then
// departs and despawns at distance, and the stop ends through
// StopEnd with the service's own end reason, the driver
// released on foot by the normal teardown. One call per stop;
// the driver must be OUT of the car (the service takes the
// car, not the man).

// The zone: stop Stopped, officer on foot within section 18's
// gate distance of the STOP VEHICLE. The plain openers consult
// the proximity half directly (their own early-outs already
// exclude placement); the full context adds
// those exclusions for the prompt and the combo.
bool StopNearStopCar(Ped ped, bool ready) {
    Pullover& s = g_stop;
    if (s.phase != 2 || !ready) return false;
    if (!s.veh || !ENTITY::DOES_ENTITY_EXIST(s.veh)) return false;
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh) return false;
    if (PED::IS_PED_IN_ANY_VEHICLE(ped, false)) return false;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
    const Vector3 vp = ENTITY::GET_ENTITY_COORDS(s.veh, false);
    return StopDist2D(pp, vp) <= kPedRange;
}
bool StopSearchContext(Ped ped, bool ready) {
    if (g_place.active) return false;
    return StopNearStopCar(ped, ready);
}
// DoorLock's arm-window yield: an armed press is a claimed
// press, like a held context.
bool StopRightArmHolds() { return g_stopRightArmAt != 0; }

// ----- the Vehicle page's binding (section 20 addendum,
// 2026-10-19: the menu DECOUPLED from the stop) -------------
// StarkillerVv: "It doesn't work when the suspect is arrested
// and placed in my car.. when I go back to the car the menu
// doesnt work.. it should work on any car at anytime." The
// doctrine he stated with it: interaction menus bind to
// whatever the officer approaches, never to stop lineage. So
// the Vehicle page no longer reads the stop's car implicitly:
// it binds to ONE vehicle at open (the combo's resolution
// calls VehPageBindTo), and every page-5/6 read — search
// state, service target, availability — goes through the
// binding. COUPLED is a derived property, not stored state:
// the bound vehicle IS the live stop's car (a stop is active
// on it) — then the stop's own fields and flows own
// everything, byte-for-byte as section 20 shipped. Otherwise
// the binding is STANDALONE: the search state is the car's
// own session memory (below, keyed by plate), the tow gate is
// "no driver seated", and the record resolves through the
// plate cache. The binding is re-validated every frame by
// VehiclePageAvailable and released when the page closes
// (StopVehicleSoloTick), so a stale binding is inert: pages
// 5/6 are a family of their own (family 3), reachable ONLY
// through the combo, which always binds first.
struct VehPageBind {
    Vehicle veh;    // the bound vehicle, 0 = none
    char plate[16]; // standalone: the car's plate (its memory key)
    int32_t memSlot; // standalone: g_vehSearchMem slot, -1 = none
    uint32_t searchedMask; // standalone working copy of the
    uint32_t foundMask;    // car's search state (the coupled
    int32_t areaItem[5];   // form reads g_stop's fields instead)
};
VehPageBind g_vehBind;
// The standalone search memory: per-vehicle, session-only,
// keyed by plate — finds on a car with no stop on it are
// remembered for the session exactly as the plate cache
// remembers its record (the doctrine's plates pattern). The
// plate record itself has no contraband field and its journal
// is frozen, so the memory lives here, officer-side, like
// MarkerPlace; eight cars is a session's worth of roadside
// searches, recycled oldest-first.
// X-9 (extended scan P4 F-2, 2026-11-14): this is the ONE
// vehicle-search memory now — a coupled (in-stop) search
// writes through to it on every mark, and StopBegin seeds
// the stop's fields from it, so a car's standalone and
// in-stop encounters share one searched/found truth
// instead of rolling independently at the boundary.
struct VehSearchMem {
    char plate[16];
    uint32_t searched;
    uint32_t found;
    int32_t item[5];
    int32_t usedAt; // game timer of the last bind/mark (recycle)
};
constexpr int32_t kVehSearchMemCap = 8;
VehSearchMem g_vehSearchMem[kVehSearchMemCap];
// Coupled = the bound vehicle is the live stop's car. Derived
// per call, never stored: a stop ending under a standalone
// binding leaves the binding standalone, and a binding made
// beside the stop car is coupled exactly while the stop is.
bool VehBindCoupled() {
    return g_vehBind.veh && g_stop.phase != 0 &&
           g_vehBind.veh == g_stop.veh;
}
// Bind the Vehicle page to a vehicle (the combo's resolution
// is the only caller): fresh standalone state, loaded from
// the car's session memory when its plate is already known.
void VehPageBindTo(Vehicle veh) {
    g_vehBind.veh = veh;
    g_vehBind.plate[0] = '\0';
    g_vehBind.memSlot = -1;
    g_vehBind.searchedMask = 0;
    g_vehBind.foundMask = 0;
    for (int32_t i = 0; i < 5; ++i) g_vehBind.areaItem[i] = 0;
    if (!veh || VehBindCoupled()) return;
    ProbeCompNatives();
    if (!VehPlateOf(veh, g_vehBind.plate, 16)) return;
    for (int32_t i = 0; i < kVehSearchMemCap; ++i) {
        VehSearchMem& m = g_vehSearchMem[i];
        if (m.plate[0] && PlateEq(m.plate, g_vehBind.plate)) {
            g_vehBind.memSlot = i;
            g_vehBind.searchedMask = m.searched;
            g_vehBind.foundMask = m.found;
            for (int32_t a = 0; a < 5; ++a)
                g_vehBind.areaItem[a] = m.item[a];
            m.usedAt = MISC::GET_GAME_TIMER();
            return;
        }
    }
}
// Officer on foot within the zone's range of the BOUND
// vehicle — StopNearStopCar's measure (2D, officer to the
// vehicle's coords, kPedRange), on the bound car instead of
// the stop's.
bool VehBindNear(Ped ped, bool ready) {
    if (!ready || !g_vehBind.veh ||
        !ENTITY::DOES_ENTITY_EXIST(g_vehBind.veh))
        return false;
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh) return false;
    if (PED::IS_PED_IN_ANY_VEHICLE(ped, false)) return false;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
    const Vector3 vp = ENTITY::GET_ENTITY_COORDS(g_vehBind.veh, false);
    return StopDist2D(pp, vp) <= kPedRange;
}
// The vehicle menu's availability (section 21), re-based on
// the binding: coupled, it is StopSearchContext exactly as
// shipped (stop Stopped, officer on foot by the stop car —
// the same gate the prompt and the combo use); standalone, it
// is the decoupled context (on duty, on foot, still beside
// the bound car). Both of the menu's pages ride on it, and
// when the context dies the open menu closes (MenuTick's
// lapse rule).
bool VehiclePageAvailable() {
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    if (!g_vehBind.veh) return false;
    if (VehBindCoupled()) return StopSearchContext(ped, ready);
    if (!g_core.onDuty) return false;
    if (g_place.active) return false;
    return VehBindNear(ped, ready);
}

// --- compartment search (the Vehicle page's sub-page) ---
constexpr int32_t kSearchAreaCount = 5;
constexpr const char* kSearchAreaNames[kSearchAreaCount] = {
    "Driver Seat", "Front Passenger", "Rear Seats", "Glovebox",
    "Trunk"};
constexpr const char* kSearchAreaLog[kSearchAreaCount] = {
    "driver seat", "front passenger", "rear seats", "glovebox",
    "trunk"};
// Per-area find chance (a v1 choice): section 18's whole-car
// roll was 40% for the one search; five independent areas at
// 20% keep a full search lively without making every
// compartment of every car dirty.
// The search state the Vehicle page reads and writes, through
// the binding: coupled, the stop's own fields (so a coupled
// search still feeds the stop — vehFoundMask is the Questions
// page's contraband truth); standalone, the binding's working
// copy, written through to the car's session memory on every
// mark. Coupled marks write through to the same memory too,
// and the stop's fields were seeded from it at StopBegin
// (X-9) — one memory, both directions.
uint32_t VehSearchedMask() {
    return VehBindCoupled() ? g_stop.vehSearchedMask
                            : g_vehBind.searchedMask;
}
uint32_t VehFoundMask() {
    return VehBindCoupled() ? g_stop.vehFoundMask
                            : g_vehBind.foundMask;
}
int32_t VehAreaItemAt(int32_t area) {
    return VehBindCoupled() ? g_stop.vehAreaItem[area]
                            : g_vehBind.areaItem[area];
}
// Find-or-allocate the memory slot for a plate: a plate
// already known keeps its slot; a new plate takes an empty
// slot or recycles the oldest, zeroed and stamped. This is
// the memory's ONE allocation path, called only from
// VehSearchMark (both branches) — the construction the
// reverse pass verified (allocation inside the mark, a
// stored index never written under a different plate: a
// binding's memSlot is reset at every bind, and a mark
// only ever runs under its own binding).
int32_t VehSearchMemSlotFor(const char* plate) {
    int32_t slot = -1, oldest = 0;
    for (int32_t i = 0; i < kVehSearchMemCap; ++i) {
        VehSearchMem& m = g_vehSearchMem[i];
        if (m.plate[0] && PlateEq(m.plate, plate)) return i;
        if (!m.plate[0]) { slot = i; break; }
        if (m.usedAt < g_vehSearchMem[oldest].usedAt)
            oldest = i;
    }
    if (slot < 0) slot = oldest; // full: recycle the oldest
    VehSearchMem& m = g_vehSearchMem[slot];
    m.searched = 0;
    m.found = 0;
    for (int32_t a = 0; a < 5; ++a) m.item[a] = 0;
    int32_t i = 0;
    while (plate[i] && i < 15) {
        m.plate[i] = plate[i];
        ++i;
    }
    m.plate[i] = '\0';
    m.usedAt = MISC::GET_GAME_TIMER();
    return slot;
}
void VehSearchMark(int32_t area, bool found, int32_t item) {
    const uint32_t bit = 1u << area;
    if (VehBindCoupled()) {
        g_stop.vehSearchedMask |= bit;
        if (found) {
            g_stop.vehFoundMask |= bit;
            g_stop.vehAreaItem[area] = item;
        }
        // X-9 write-through: the coupled mark ALSO lands
        // in the plate memory, whole. The stop's fields
        // were seeded from that memory at StopBegin, so
        // the stop's state is the memory's state plus this
        // stop's marks — writing it back loses nothing,
        // and the next encounter (either kind) inherits it.
        char plate[16];
        plate[0] = '\0';
        if (VehPlateOf(g_stop.veh, plate,
                       int32_t(sizeof(plate))) &&
            plate[0]) {
            VehSearchMem& m =
                g_vehSearchMem[VehSearchMemSlotFor(plate)];
            m.searched = g_stop.vehSearchedMask;
            m.found = g_stop.vehFoundMask;
            for (int32_t a = 0; a < 5; ++a)
                m.item[a] = g_stop.vehAreaItem[a];
            m.usedAt = MISC::GET_GAME_TIMER();
        }
        return;
    }
    g_vehBind.searchedMask |= bit;
    if (found) {
        g_vehBind.foundMask |= bit;
        g_vehBind.areaItem[area] = item;
    }
    if (!g_vehBind.plate[0]) return; // no key, no memory
    if (g_vehBind.memSlot < 0)
        g_vehBind.memSlot = VehSearchMemSlotFor(g_vehBind.plate);
    VehSearchMem& m = g_vehSearchMem[g_vehBind.memSlot];
    m.searched = g_vehBind.searchedMask;
    m.found = g_vehBind.foundMask;
    m.item[area] = g_vehBind.areaItem[area];
    m.usedAt = MISC::GET_GAME_TIMER();
}
// X-9's read half: StopBegin seeds the stop's search
// fields from the plate memory (declared in pullover.h).
// A pure read — no allocation, no usedAt touch.
void VehSearchMemSeedStop() {
    Pullover& s = g_stop;
    if (!s.veh) return;
    char plate[16];
    plate[0] = '\0';
    if (!VehPlateOf(s.veh, plate, int32_t(sizeof(plate))) ||
        !plate[0])
        return;
    for (int32_t i = 0; i < kVehSearchMemCap; ++i) {
        const VehSearchMem& m = g_vehSearchMem[i];
        if (m.plate[0] && PlateEq(m.plate, plate)) {
            s.vehSearchedMask = m.searched;
            s.vehFoundMask = m.found;
            for (int32_t a = 0; a < 5; ++a)
                s.vehAreaItem[a] = m.item[a];
            return;
        }
    }
}
// X-6 (extended scan, 2026-11-14): whose contraband seeds a
// Vehicle-page search — the coupled stop's driver, or the
// standalone car's seated driver when he has a resolved
// persona. No driver (or no persona), no seed: the shipped
// flat rate stands.
bool VehSearchDriverContraband() {
    PersonaRec* p = nullptr;
    if (VehBindCoupled()) {
        p = StopDriverPersona();
    } else if (g_vehBind.veh && g_p2n.seatPed) {
        const Ped drv = VEHICLE::GET_PED_IN_VEHICLE_SEAT(
            g_vehBind.veh, -1, false);
        if (drv) p = FindPersona(int32_t(drv));
    }
    return p && p->ready && p->contraband != 0;
}
void StopSearchArea(int32_t area) {
    Pullover& s = g_stop;
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    // The gate is the binding's proximity: coupled, the shipped
    // zone test on the stop car; standalone, beside the bound
    // car on duty. Same refusal line either way.
    const bool near =
        VehBindCoupled()
            ? StopNearStopCar(ped, ready)
            : (g_core.onDuty && VehBindNear(ped, ready));
    if (!near) {
        Notify("Search - stand by the vehicle");
        return;
    }
    const uint32_t bit = 1u << area;
    if (VehSearchedMask() & bit) {
        Notify("Already searched");
        return;
    }
    bool found = false;
    int32_t item = 0;
    // X-6: seeded by the driver's contraband truth — 50% per
    // compartment when he carries, the shipped 20% when not.
    const int32_t findPct = VehSearchDriverContraband()
                                ? kSearchFindPctSeeded
                                : kSearchFindPct;
    if (g_sn.randomInt &&
        MISC::GET_RANDOM_INT_IN_RANGE(0, 100) < findPct) {
        found = true;
        item = MISC::GET_RANDOM_INT_IN_RANGE(0, kClVehDrawCount);
    }
    VehSearchMark(area, found, item);
    StrBuf msg;
    if (found) {
        msg.Add("Search: found ");
        msg.Add(kClVehItems[item].name);
    } else {
        msg.Add("Search: nothing of interest");
    }
    Notify(msg.buf);
    // The journal's encoding grew an area with this menu: b =
    // area * 2 + found (api.h EV_VEHICLE_SEARCH). Standalone
    // there is no stop driver to journal against: a = 0.
    PushEvent(LxApi::EV_VEHICLE_SEARCH,
              VehBindCoupled() ? int32_t(s.driver) : 0,
              area * 2 + (found ? 1 : 0));
    const uint32_t m =
        g_vehBind.veh && ENTITY::DOES_ENTITY_EXIST(g_vehBind.veh)
            ? uint32_t(ENTITY::GET_ENTITY_MODEL(g_vehBind.veh))
            : StopLogModel();
    StopLogVehSearch(m ? VehicleModelKey(m) : nullptr, m,
                     kSearchAreaLog[area], found,
                     found ? kClVehItems[item].name : nullptr);
}
int32_t SearchMenuRowCount() { return kSearchAreaCount; }
void SearchMenuRow(int32_t row, const char*& label, StrBuf& value) {
    label = kSearchAreaNames[row];
    const uint32_t bit = 1u << row;
    if (!(VehSearchedMask() & bit))
        value.Add("Not searched");
    else if (VehFoundMask() & bit)
        value.Add(kClVehItems[VehAreaItemAt(row)].name);
    else
        value.Add("Clean");
}
void SearchMenuActivateRow(int32_t row) { StopSearchArea(row); }
void SearchMenuFooter(StrBuf& out) {
    out.Add("One search per compartment");
}

// --- tow / insurance services ---
constexpr uint32_t kSvcFlatbedModel = 0x50B0215Au; // "flatbed"
constexpr int32_t kSvcDriverType = 4; // dev_ng PEDTYPE_CIVMALE
constexpr int32_t kSvcLoadMs = 5000;  // staged-load deadline
constexpr int32_t kSvcDriveTimeoutMs = 120000; // absolute enroute
                                               // backstop (the
                                               // watchdog judges)
constexpr int32_t kSvcPauseMs = 2500;         // the loading pause
constexpr int32_t kSvcDepartMs = 40000;       // depart release cap
constexpr float kSvcSpawnBack = 70.0f;  // the offset fallback's
                                        // spawn distance
constexpr float kSvcArriveDist = 9.0f;  // en route -> pause
constexpr float kSvcDespawnDist = 130.0f;
// The service drive mode (2026-11-14, the tow pass): the
// shipped kFollowFootFlags (DF_StopForCars | DF_StopForPeds,
// nothing else) makes the truck WAIT behind whatever blocks
// its lane instead of steering around it — the transport
// machine's convicted inching class, whose fix (kPtxDriveMode
// in custody.cpp) added the same two bits. The service drive
// adds DF_SteerAroundStationaryCars (8) and
// DF_SteerAroundObjects (32) (dev_ng commands_vehicle.sch
// DRIVINGMODE); PC's tow drives with its DriveAround flags
// set (Arrest Manager's driveToEntity).
constexpr int32_t kSvcDriveMode = kFollowFootFlags | 8 | 32;
// The spawn solve's bands (2026-11-14, PC's GetSpawnPoint
// discipline — Arrest Manager's SceneManager): candidate
// street nodes are sampled on a ring around the target car
// and must land inside the distance band, on the car's own
// level (the Z band is what keeps a deck above the car from
// passing), and clear of the officer.
constexpr float kSvcSpawnRingM = 65.0f;  // sample ring radius
constexpr float kSvcSpawnMinM = 40.0f;   // node band, near edge
constexpr float kSvcSpawnMaxM = 95.0f;   // node band, far edge
constexpr float kSvcSpawnLevelM = 4.0f;  // |dz| band: spawn solve
                                         // and the relocate pick
constexpr float kSvcArriveLevelM = 3.5f; // |dz| band, arrival
// The arrival watchdog (2026-10-20, the transport machine's
// pattern and numbers): the enroute leg is judged on distance
// progress, not a flat clock — beating the best-so-far by
// >= kSvcProgressM restarts the kSvcStuckMs window. The old
// flat 45 s timer fired on a truck closing slowly and let a
// wedged one sit the whole 45 s before the handover faked
// the tow in place (register G-14).
constexpr int32_t kSvcStuckMs = 18000;  // no-progress window
constexpr float kSvcProgressM = 5.0f;   // progress that restarts it
constexpr int32_t kSvcMaxReloc = 1;     // node repositions before
                                        // the close placement
constexpr float kSvcNodeMaxM = 25.0f;   // a node farther than this
                                        // from the car is no node
// The G-14 watchdog constants, pinned exactly (K-03, 2026-10-20):
// the no-progress window, the progress that restarts it, the
// relocate budget, and the 120 s absolute enroute backstop.
// Amended 2026-11-14 (the tow pass, StarkillerVv's order): the
// relocate budget is 1 — one node reposition, then the close
// placement at the car (PC's ladder), then the loud
// unreachable failure; the G-14 ladder's last resort, an
// in-place completion that deleted the car and claimed the
// tow, is removed.
bool SvcPinsSelfTest() {
    return kSvcStuckMs == 18000 && kSvcProgressM == 5.0f &&
           kSvcMaxReloc == 1 && kSvcDriveTimeoutMs == 120000;
}
// The service object: officer-side machinery like MarkerPlace,
// NOT stop state — the handover ends the stop through StopEnd
// while the responder is still departing, so its handles must
// live somewhere StopEnd's zeroing cannot reach. Plain members,
// no initializers (the state rule): .bss zero = kSvcNone.
VehicleService g_svc;

// The tow/insurance responder is a system-owned ped while his
// service runs (the contact exclusion + the read-only bind's
// owner table, 2026-10-21): the menu opens on him, but no
// interaction may task or claim him away from the service.
bool SvcResponderOwned(Ped ped) {
    return ped && g_svc.stage != kSvcNone && g_svc.driver == ped;
}

void StopServiceRelease() {
    // Release what the service spawned (the game's own cleanup
    // takes them at distance) and forget the handles.
    if (g_svc.driver && ENTITY::DOES_ENTITY_EXIST(g_svc.driver) &&
        g_sn.pedDone) {
        Ped d = g_svc.driver;
        ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&d);
    }
    if (g_svc.veh && ENTITY::DOES_ENTITY_EXIST(g_svc.veh) &&
        g_sn.vehDone) {
        Vehicle v = g_svc.veh;
        ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(&v);
    }
    g_svc.veh = 0;
    g_svc.driver = 0;
}
void StopServiceReset() {
    // Blip variety N1: the responder's mark never outlives the
    // call — every exit funnels through this reset, so its
    // removal here is the failsafe behind the handover's own.
    StopRemoveBlip(g_svc.blip);
    g_svc.stage = kSvcNone;
    g_svc.kind = 0;
    g_svc.model = 0;
    g_svc.at = 0;
    g_svc.veh = 0;
    g_svc.driver = 0;
    g_svc.target = 0;
    g_svc.coupled = false;
    g_svc.wdBest = 0.0f;
    g_svc.wdAt = 0;
    g_svc.reloc = 0;
}
// Stage lines for stations.txt, on the request line's own
// channel (StopLogCp): the request was the only line this
// machine ever wrote, so a wedged drive-in left nothing in
// the log to convict. kind is read live — callers log before
// any reset.
void StopServiceLog(const char* what) {
    char line[64];
    int len = 0;
    line[0] = '\0';
    LogCat(line, len, 64,
           g_svc.kind == 1 ? "service=tow " : "service=insurance ");
    LogCat(line, len, 64, what);
    StopLogCp(line);
}
// StopEnd's hook: an in-flight COUPLED call dies with its stop
// (release + forget — nothing keeps ticking); a departing
// responder is already the game's and finishes under the
// service tick. A standalone call (section 20 addendum)
// belongs to no stop: StopEnd never tears it down.
void StopServiceTeardown() {
    if (g_svc.stage == kSvcNone || g_svc.stage == kSvcDepart)
        return;
    if (!g_svc.coupled) return;
    StopServiceRelease();
    StopServiceReset();
}
void StopServiceFail() {
    StopServiceLog("fail");
    StopServiceRelease();
    StopServiceReset();
    Notify("Service unavailable");
}
// The unreachable outcome (2026-11-14, the tow pass): the
// responder had its reposition and its close placement and
// still never arrived. PC never fakes this — Arrest Manager
// tells the player the car can't be reached and cancels. So:
// a named line in the log, a plain answer in the feed, the
// truck released, the service slot freed, and the target car
// LEFT WHERE IT STANDS (the shipped ladder deleted it in
// place and reported a tow that never happened).
void StopServiceUnreachable() {
    StopServiceLog("fail reason=unreachable");
    Notify(g_svc.kind == 1 ? "Tow truck couldn't reach the vehicle"
                           : "Insurance couldn't reach the vehicle");
    StopServiceRelease();
    StopServiceReset();
}
// The handover: after the pause beside the car, the
// responder takes the car. (The watchdog's spent ladder used
// to complete here in place; since the 2026-11-14 tow pass
// that outcome is StopServiceUnreachable — a loud failure —
// and this function runs only on a real arrival, so its
// `arrived` argument is always true.) The
// TOW take is a real attach: ATTACH_VEHICLE_TO_TOW_TRUCK
// verifies in dev_ng (commands_vehicle.sch:3465,
// 0xad0c529621854370) AND MG ships a call site — its tow-hook
// feature (features_main.sch) calls it as (truck, towed, -1,
// <<0.0, -1.5, 0.0>>) — so the towtruck leaves with the car on
// its hook, bone -1 and MG's offset, exactly as shipped. The
// INSURANCE take stays a delete-in-place — "loaded": the
// verified call site is a tow hook, and a flatbed load is not
// that native's shipped use. If the attach probe is missing
// the tow falls back to the same delete. The stop ends with the
// service's reason; the stop's driver is released on foot by
// StopEnd's normal teardown (which also marks the stop car
// no-longer-needed, so an attached car is the game's to clean
// up with its truck).
void StopServiceHandover(bool arrived) {
    // Blip variety N1: the mark's span is the run in — request
    // to arrival. The handover is the arrival; the mark
    // retires here (the reset's removal is the failsafe for
    // every path that never arrives).
    StopRemoveBlip(g_svc.blip);
    const int32_t kind = g_svc.kind;
    const Vehicle car = g_svc.target; // captured at request: a
                                      // coupled StopEnd zeroes the
                                      // stop's fields below
    const Vehicle truck = g_svc.veh; // likewise
    g_svc.stage = kSvcDepart;
    g_svc.at = MISC::GET_GAME_TIMER();
    // A coupled handover ends the stop with the service's own
    // reason (the checkpoint's DUI tow arrives here); a
    // standalone handover just takes the car — there is no stop
    // to end.
    // Batch 2 (BF2, B-5): the seize/wander half — the car's
    // latched occupants get out and wander where it was
    // seized (PC's Tasks.Wander on a seized vehicle). Armed
    // BEFORE the coupled StopEnd zeroes the latched set, on
    // the service's own target car; a standalone handover
    // arms nothing (no stop, no latched occupants).
    StopSeizeWander(car);
    if (g_svc.coupled)
        StopEnd(kind == 1 ? kStopTowed : kStopInsured);
    bool attached = false;
    if (kind == 1 && arrived && g_sn.attachTow && car &&
        ENTITY::DOES_ENTITY_EXIST(car) && truck &&
        ENTITY::DOES_ENTITY_EXIST(truck)) {
        // PC's hook discipline, copied (Arrest Manager's
        // VehicleManager::towVehicle — the working tow): the
        // game command behind the attach checks no geometry
        // at all (commands_vehicle.cpp, CommandAttachVehicle-
        // ToTowTruck: it finds the tow-arm gadget and attaches
        // from wherever the car sits), so the caller stages
        // the car — PC sets it 7 m behind the truck with its
        // heading aligned to the truck's, and only then
        // attaches. The shipped code attached from wherever
        // the truck stopped inside the 9 m arrival radius,
        // with the car at whatever angle it was parked at.
        if (g_sn.offset) {
            const Vector3 hook =
                ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(
                    truck, MakeVec(0.0f, -7.0f, 0.0f));
            ENTITY::SET_ENTITY_COORDS(car, hook, false, false,
                                      false, true);
            if (g_sn.setHeading)
                ENTITY::SET_ENTITY_HEADING(
                    car, ENTITY::GET_ENTITY_HEADING(truck));
            if (g_p2n.groundVeh)
                VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(car, 5.0f);
        }
        // MG's shipped arguments, verbatim: bone -1 (the hook),
        // offset (0.0, -1.5, 0.0) behind it.
        VEHICLE::ATTACH_VEHICLE_TO_TOW_TRUCK(
            truck, car, -1, MakeVec(0.0f, -1.5f, 0.0f));
        attached = true;
    }
    if (!attached && car && ENTITY::DOES_ENTITY_EXIST(car) &&
        g_p2n.delVeh) {
        Vehicle v = car;
        ENTITY::DELETE_VEHICLE(&v);
    }
    StopServiceLog(arrived ? "handover arrived=1"
                           : "handover arrived=0");
    Notify(kind == 1 ? "Vehicle towed" : "Vehicle loaded");
    if (g_svc.driver && ENTITY::DOES_ENTITY_EXIST(g_svc.driver) &&
        g_svc.veh && ENTITY::DOES_ENTITY_EXIST(g_svc.veh) &&
        g_sn.driveWander)
        TASK::TASK_VEHICLE_DRIVE_WANDER(g_svc.driver, g_svc.veh,
                                        30.0f, 786469); // AVOIDCARS
}
// The port-correct "is a driver seated" test (section 21.8's
// class): GET_PED_IN_VEHICLE_SEAT names the seat's occupant,
// and IS_PED_IN_ANY_VEHICLE answers whether he is really in a
// car — never the sticky GET_VEHICLE_PED_IS_IN.
bool VehDriverSeated(Vehicle veh) {
    if (!veh || !ENTITY::DOES_ENTITY_EXIST(veh)) return false;
    ProbePhase2Natives();
    if (!g_p2n.seatPed || !g_p2n.inAnyVeh) return false;
    const Ped drv = VEHICLE::GET_PED_IN_VEHICLE_SEAT(veh, -1, false);
    if (!drv || !ENTITY::DOES_ENTITY_EXIST(drv)) return false;
    return PED::IS_PED_IN_ANY_VEHICLE(drv, false);
}
// The coupled service gate's own question (2026-11-14 fix):
// is the man this stop / contact is about still inside THE
// CAR BEING TAKEN? The shipped gate asked StopDriverOut —
// "not in ANY vehicle" — so a driver arrested and placed in
// the back of the PATROL car failed it forever: the tow of
// HIS car refused with "order the driver out first" while he
// sat in custody behind the officer (his 2026-11-14 run,
// seed 281). The service takes the car, not the man; a man
// seated anywhere else — the patrol car's back seat above
// all — is out of the target as far as the service cares.
// The test is IS_PED_IN_VEHICLE against the target itself
// (dev_ng commands_ped.sch:3248, 0xf6f5d18ef8eab859; SDK
// natives.h:15432; game commands_ped.cpp:464 + registration
// :13618) — a per-vehicle read, never the sticky
// GET_VEHICLE_PED_IS_IN. A driver genuinely sitting in his
// own car still refuses, unchanged. Probe miss: the shipped
// StopDriverOut test stands (the conservative reading).
bool StopServiceDriverOutOf(Vehicle target) {
    const Ped man = g_contact.active ? g_contact.ped : g_stop.driver;
    if (!man || !ENTITY::DOES_ENTITY_EXIST(man)) return true;
    if (!target || !ENTITY::DOES_ENTITY_EXIST(target)) return true;
    ProbePhase2Natives();
    if (!g_p2n.inVeh) return StopDriverOut();
    return !PED::IS_PED_IN_VEHICLE(man, target, false);
}
void StopServiceRequestFor(int32_t kind, Vehicle target,
                           bool coupled) {
    if (g_svc.stage != kSvcNone) {
        Notify("Service already called");
        return;
    }
    if (!target || !ENTITY::DOES_ENTITY_EXIST(target)) {
        Notify("Service unavailable");
        return;
    }
    if (coupled) {
        // The driver-out gate: the service takes the car, not
        // the man (the checkpoint's DUI tow arrives with the
        // driver ordered out and custody-claimed). The test is
        // against the TARGET car (StopServiceDriverOutOf): a
        // driver placed in the patrol car's back seat is out
        // of his own car and the service runs — the shipped
        // any-vehicle form of this gate refused that tow.
        if (!StopServiceDriverOutOf(target)) {
            Notify(kind == 1 ? "Tow - order the driver out first"
                             : "Insurance - order the driver out "
                                "first");
            return;
        }
    } else {
        // The standalone gate: outside a stop there is no order
        // to give — the car must simply be driverless.
        if (VehDriverSeated(target)) {
            Notify(kind == 1 ? "Tow - the driver is still in the "
                               "vehicle"
                             : "Insurance - the driver is still in "
                               "the vehicle");
            return;
        }
    }
    if (!g_p2n.createVeh || !g_sn.createPedIn) {
        Notify("Service unavailable");
        return;
    }
    g_svc.kind = kind;
    g_svc.model = kind == 1 ? kSvcTowModel : kSvcFlatbedModel;
    g_svc.target = target;
    g_svc.coupled = coupled;
    g_svc.stage = kSvcLoad;
    g_svc.at = MISC::GET_GAME_TIMER() + kSvcLoadMs;
    STREAMING::REQUEST_MODEL(g_svc.model);
    STREAMING::REQUEST_MODEL(kSvcDriverModel);
    StrBuf m;
    m.Add(kind == 1 ? "Tow truck dispatched" : "Insurance dispatched");
    // Cheap flavor only (no gate): a policy the record says is
    // not in force gets named in the confirmation and the log.
    // Coupled, the record is the stop's own (rolled at the
    // Request ID reveal); standalone, it is the bound car's
    // plate-cache record, resolved on first contact.
    bool invalid = false;
    if (kind == 2) {
        if (coupled) {
            invalid = g_stop.vehRecRolled && !g_stop.vehInsValid;
        } else {
            bool ins = true, reg = true;
            if (VehRecInsRegFor(target, ins, reg)) invalid = !ins;
        }
    }
    if (invalid) m.Add(" - policy not in force");
    Notify(m.buf);
    char line[64];
    int len = 0;
    line[0] = '\0';
    LogCat(line, len, 64,
           kind == 1 ? "service=tow requested"
                     : "service=insurance requested");
    if (!coupled) LogCat(line, len, 64, " standalone");
    if (invalid) LogCat(line, len, 64, " policy=invalid");
    StopLogCp(line);
}
// The coupled entry: the checkpoint's direct call (a live stop
// on its detained car) and the legacy path. Kept byte-identical
// in behaviour for every existing caller.
void StopServiceRequest(int32_t kind) {
    StopServiceRequestFor(kind, g_stop.veh, true);
}
// The Vehicle menu's entry: the bound car's own call — coupled
// exactly while the binding is, standalone otherwise.
void VehServiceRequest(int32_t kind) {
    if (!g_vehBind.veh ||
        !ENTITY::DOES_ENTITY_EXIST(g_vehBind.veh)) {
        Notify("Service unavailable");
        return;
    }
    StopServiceRequestFor(kind, g_vehBind.veh, VehBindCoupled());
}
// The arrival watchdog's answer to a stuck window (the
// transport machine's pattern, sized to this machine): the
// SAME truck is re-placed — it carries nothing, so its
// handles stay valid and no staged reload is needed — and
// drives again. A regular relocate puts it at the vehicle
// node nearest the target car (the services' own query): a
// fresh approach from the road the car sits on, instead of
// the spawn-side path that wedged. The fallback puts it at
// the handover point itself (the node route has had its
// chances, or the nearest node is still too far from the
// car). Dest is recomputed from the target's live position
// and the watchdog restarts against the new leg.
void StopServiceRelocate(int32_t now, bool fallback) {
    const Vehicle tgt = g_svc.target;
    const Vehicle truck = g_svc.veh;
    if (!tgt || !ENTITY::DOES_ENTITY_EXIST(tgt) || !truck ||
        !ENTITY::DOES_ENTITY_EXIST(truck) || !g_svc.driver ||
        !ENTITY::DOES_ENTITY_EXIST(g_svc.driver))
        return;
    Notify(g_svc.kind == 1 ? "Tow truck re-routed"
                           : "Insurance re-routed");
    StopServiceLog(fallback ? "fallback"
                            : (g_svc.reloc == 1 ? "reroute n=1"
                                                : "reroute n=2"));
    const Vector3 tp = ENTITY::GET_ENTITY_COORDS(tgt, false);
    const Vector3 dp =
        g_sn.offset
            ? ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(
                  tgt, MakeVec(0.0f, -9.0f, 0.0f))
            : tp;
    Vector3 sp = dp;
    float sh = ENTITY::GET_ENTITY_HEADING(tgt);
    bool placed = false;
    if (!fallback && g_sn.nodeHead) {
        Vector3 node;
        float nh = 0.0f;
        // The level band (2026-11-14, the tow pass): a node on
        // the deck above the car is within 25 m on the map and
        // a level away in the world — it is no node for this
        // car. PC's close-spawn solve rejects on the same
        // |dz| test.
        if (PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(
                tp, &node, &nh, 1, 3.0f, 0.0f) &&
            StopDist2D(node, tp) <= kSvcNodeMaxM) {
            float ndz = node.z - tp.z;
            if (ndz < 0.0f) ndz = -ndz;
            if (ndz <= kSvcSpawnLevelM) {
                sp = node;
                sh = nh;
                placed = true;
            }
        }
    }
    if (!placed) {
        // At the handover point itself, ground-snapped (the
        // spawn block's own recipe): arrival registers on the
        // next tick and the take is the real one.
        float gz = dp.z;
        if (g_sn.groundZ) {
            float t = 0.0f;
            if (MISC::GET_GROUND_Z_FOR_3D_COORD(
                    MakeVec(dp.x, dp.y, dp.z + 5.0f), &t, false,
                    false))
                gz = t;
        }
        sp = MakeVec(dp.x, dp.y, gz);
    }
    ENTITY::SET_ENTITY_COORDS(truck, sp, false, false, false,
                              true);
    if (g_sn.setHeading) ENTITY::SET_ENTITY_HEADING(truck, sh);
    if (g_p2n.groundVeh)
        VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(truck, 5.0f);
    if (g_sn.fwdSpeed)
        VEHICLE::SET_VEHICLE_FORWARD_SPEED(truck, 0.0f);
    g_svc.destX = dp.x;
    g_svc.destY = dp.y;
    g_svc.destZ = dp.z;
    if (g_sn.driveToCoord)
        TASK::TASK_VEHICLE_DRIVE_TO_COORD(
            g_svc.driver, truck, dp, 13.0f, 0, g_svc.model,
            kSvcDriveMode, 2.0f, 4.0f);
    g_svc.wdBest = StopDist2D(sp, dp);
    g_svc.wdAt = now;
}
// The spawn solve (2026-11-14, the tow pass — PC's discipline
// copied from Arrest Manager's SceneManager::GetSpawnPoint
// and its acceptance loop): the responder spawns ON A STREET
// NODE at drive-in distance from the target car, never from a
// raw offset in the car's own frame. PC samples street
// positions around the target and accepts one only when the
// straight-line distance is past its spawn band's near edge
// (its SceneManagementSpawnDistance − 15), the road travel
// distance is sane, and the node heading faces the job; its
// close-spawn fallback rejects any point more than 3 m off
// the car's level. The shipped spawn — an offset 70 m behind
// the car in the car's frame, ground-snapped, no road, level
// or clearance test anywhere, and the car's own position as
// the probe-miss fallback — put the truck on top of a parked
// callout car (StarkillerVv's 2026-11-14 run: "spawned right
// over it") and left it no sane approach.
// The solve, in order:
//   0 — a vehicle node sampled on the kSvcSpawnRingM ring
//       around the car (8 bearings), inside the distance band
//       [kSvcSpawnMinM, kSvcSpawnMaxM], within the level band,
//       and at least 15 m from the officer when his position
//       is known. First passing node wins; its heading is the
//       road's own.
//   1 — the node nearest the car itself, if it stands at
//       least 15 m clear of the car, on its level, and at
//       least 10 m from the officer (a car beside a quiet
//       street still gets a road spawn).
//   2 — the shipped offset point (node deserts, probe miss):
//       70 m behind the car in its frame, target heading.
int32_t StopServiceSpawnSolve(Vehicle tgt, Ped ped, bool ready,
                              Vector3& outPos, float& outHeading) {
    const Vector3 tp = ENTITY::GET_ENTITY_COORDS(tgt, false);
    if (g_sn.nodeHead) {
        const float kHalfPi = 1.57079633f;
        for (int32_t b = 0; b < 8; ++b) {
            const float ang = float(b) * (kHalfPi * 0.5f);
            const Vector3 probe = MakeVec(
                tp.x + DoorSin(ang) * kSvcSpawnRingM,
                tp.y + DoorCos(ang) * kSvcSpawnRingM, tp.z);
            Vector3 node;
            float nh = 0.0f;
            if (!PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(
                    probe, &node, &nh, 1, 3.0f, 0.0f))
                continue;
            const float d = StopDist2D(node, tp);
            if (d < kSvcSpawnMinM || d > kSvcSpawnMaxM) continue;
            float dz = node.z - tp.z;
            if (dz < 0.0f) dz = -dz;
            if (dz > kSvcSpawnLevelM) continue;
            if (ready && ped) {
                const Vector3 op =
                    ENTITY::GET_ENTITY_COORDS(ped, false);
                if (StopDist2D(node, op) < 15.0f) continue;
            }
            outPos = node;
            outHeading = nh;
            return 0;
        }
        Vector3 node;
        float nh = 0.0f;
        if (PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(
                tp, &node, &nh, 1, 3.0f, 0.0f)) {
            float dz = node.z - tp.z;
            if (dz < 0.0f) dz = -dz;
            bool ok = StopDist2D(node, tp) >= 15.0f &&
                      dz <= kSvcSpawnLevelM;
            if (ok && ready && ped) {
                const Vector3 op =
                    ENTITY::GET_ENTITY_COORDS(ped, false);
                ok = StopDist2D(node, op) >= 10.0f;
            }
            if (ok) {
                outPos = node;
                outHeading = nh;
                return 1;
            }
        }
    }
    outPos = g_sn.offset
        ? ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(
              tgt, MakeVec(0.0f, -kSvcSpawnBack, 0.0f))
        : tp;
    outHeading = ENTITY::GET_ENTITY_HEADING(tgt);
    return 2;
}
void StopServiceTick(Ped ped, bool ready, int32_t now) {
    ProbeStopNatives();
    if (g_svc.stage == kSvcNone) return;
    // The target car: captured at request (g_svc.target) — the
    // stop car for a coupled call, the bound car standalone.
    // The tick reads it, never g_stop again, so a standalone
    // responder finishes its run even with no stop in the world.
    const Vehicle tgt = g_svc.target;
    if (g_svc.stage == kSvcLoad) {
        if (!STREAMING::HAS_MODEL_LOADED(g_svc.model) ||
            !STREAMING::HAS_MODEL_LOADED(kSvcDriverModel)) {
            if (now > g_svc.at) {
                STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_svc.model);
                STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(
                    kSvcDriverModel);
                StopServiceFail();
            }
            return;
        }
        // Spawn on the road, solved around the target car
        // (StopServiceSpawnSolve — the PC discipline): a real
        // vehicle node at drive-in distance, on the car's own
        // level, clear of the car and the officer.
        if (!tgt || !ENTITY::DOES_ENTITY_EXIST(tgt)) {
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_svc.model);
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(kSvcDriverModel);
            StopServiceLog("fail reason=target");
            StopServiceReset();
            return;
        }
        Vector3 sp;
        float sHeading = 0.0f;
        const int32_t spawnBranch =
            StopServiceSpawnSolve(tgt, ped, ready, sp, sHeading);
        float gz = sp.z;
        if (spawnBranch == 2 && g_sn.groundZ) {
            // Only the offset fallback keeps the shipped
            // ground snap; a node's z is already road level.
            float t = 0.0f;
            if (MISC::GET_GROUND_Z_FOR_3D_COORD(
                    MakeVec(sp.x, sp.y, sp.z + 5.0f), &t, false,
                    false))
                gz = t;
        }
        Vehicle nv = VEHICLE::CREATE_VEHICLE(
            g_svc.model, MakeVec(sp.x, sp.y, gz), sHeading, false,
            false, false);
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_svc.model);
        if (!nv) {
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(kSvcDriverModel);
            StopServiceFail();
            return;
        }
        g_svc.veh = nv;
        if (g_p2n.groundVeh)
            VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(nv, 5.0f);
        if (g_p2n.mission)
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(nv, true, true);
        const Ped drv = PED::CREATE_PED_INSIDE_VEHICLE(
            nv, kSvcDriverType, kSvcDriverModel, -1, false, false);
        STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(kSvcDriverModel);
        if (!drv) {
            StopServiceFail(); // releases the truck with the call
            return;
        }
        g_svc.driver = drv;
        if (g_p2n.mission)
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(drv, true, true);
        // Blip variety N1 (2026-11-14): the responder drives in
        // under its trade icon — the tow truck (68) in orange
        // for a tow, in white for the insurance carrier — from
        // here to the handover.
        if (g_sn.blipAdd) {
            g_svc.blip = HUD::ADD_BLIP_FOR_ENTITY(nv);
            if (g_svc.blip) {
                BlipGraveyardForget(g_svc.blip);
                BlipSetSprite(g_svc.blip, 68); // TOW_TRUCK
                if (g_sn.blipColour)
                    HUD::SET_BLIP_COLOUR(g_svc.blip,
                                         g_svc.kind == 1 ? 51 : 4);
            }
        }
        if (g_sn.keepTask) PED::SET_PED_KEEP_TASK(drv, true);
        if (g_sn.blockEvents)
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(drv, true);
        const Vector3 dp =
            g_sn.offset
                ? ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(
                      tgt, MakeVec(0.0f, -9.0f, 0.0f))
                : ENTITY::GET_ENTITY_COORDS(tgt, false);
        g_svc.destX = dp.x;
        g_svc.destY = dp.y;
        g_svc.destZ = dp.z;
        if (g_sn.driveToCoord)
            TASK::TASK_VEHICLE_DRIVE_TO_COORD(
                drv, nv, dp, 13.0f, 0, g_svc.model, kSvcDriveMode,
                2.0f, 4.0f);
        g_svc.stage = kSvcEnroute;
        g_svc.at = now;
        g_svc.wdBest = StopDist2D(sp, dp);
        g_svc.wdAt = now;
        g_svc.reloc = 0;
        StopServiceLog(spawnBranch == 0
                           ? "spawn=node"
                           : (spawnBranch == 1 ? "spawn=node-near"
                                               : "spawn=offset"));
        StopServiceLog("stage=enroute");
        return;
    }
    if (g_svc.stage == kSvcEnroute) {
        const bool vehOk = g_svc.veh &&
                           ENTITY::DOES_ENTITY_EXIST(g_svc.veh);
        const bool drvOk = g_svc.driver &&
                           ENTITY::DOES_ENTITY_EXIST(g_svc.driver);
        if (!vehOk || !drvOk) { // the responder died en route
            // Release whichever handle survives before forgetting
            // it (the depart path's discipline): a mission-entity
            // truck left marked needed with no driver and no tick
            // would orphan in the world.
            StopServiceLog("fail reason=responder");
            StopServiceRelease();
            StopServiceReset();
            return;
        }
        if (!tgt || !ENTITY::DOES_ENTITY_EXIST(tgt)) {
            // The car being serviced vanished mid-drive (the
            // Load stage's own case, one stage later): there
            // is nothing to take — release and forget, rather
            // than drive to the stale point and report a tow
            // that never happened.
            StopServiceLog("fail reason=target");
            StopServiceRelease();
            StopServiceReset();
            return;
        }
        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(g_svc.veh, false);
        const float d = StopDist2D(
            vp, MakeVec(g_svc.destX, g_svc.destY, g_svc.destZ));
        // Arrival is judged with a level band, not on the map
        // alone (2026-11-14, the tow pass — PC's parking phase
        // tests |dz| the same way): a truck on the deck above
        // the car is inside 9 m in 2D and a level away in the
        // world; the shipped 2D-only test called that arrived
        // and attached across the levels.
        float dzv = vp.z - g_svc.destZ;
        if (dzv < 0.0f) dzv = -dzv;
        if (d <= kSvcArriveDist && dzv <= kSvcArriveLevelM) {
            if (g_sn.fwdSpeed)
                VEHICLE::SET_VEHICLE_FORWARD_SPEED(g_svc.veh, 0.0f);
            g_svc.stage = kSvcPause;
            g_svc.at = now;
            StopServiceLog("stage=pause");
        } else if (now - g_svc.at > kSvcDriveTimeoutMs) {
            // The absolute backstop: the watchdog below does
            // the real judging; this only fires if a leg
            // somehow outlives every window. The shipped
            // backstop FAKE-COMPLETED here (the car deleted in
            // place, a tow claimed); it fails loud now.
            StopServiceUnreachable();
        } else if (d < g_svc.wdBest - kSvcProgressM) {
            // Material progress: the window restarts. A truck
            // closing slowly in traffic never trips the
            // watchdog — only a wedged one does.
            g_svc.wdBest = d;
            g_svc.wdAt = now;
        } else if (now - g_svc.wdAt >= kSvcStuckMs) {
            if (g_svc.reloc < kSvcMaxReloc) {
                ++g_svc.reloc;
                StopServiceRelocate(now, false);
            } else if (g_svc.reloc == kSvcMaxReloc) {
                ++g_svc.reloc;
                StopServiceRelocate(now, true);
            } else {
                // The ladder is spent — a fresh node and the
                // close placement both failed to arrive (PC's
                // two reposition steps). The shipped last
                // resort completed in place here and claimed a
                // tow that never happened; the call now fails
                // loud and leaves the car where it stands.
                StopServiceUnreachable();
            }
        }
        return;
    }
    if (g_svc.stage == kSvcPause) {
        if (now - g_svc.at >= kSvcPauseMs) StopServiceHandover(true);
        return;
    }
    // kSvcDepart: the stop is over (its handover ended it); the
    // responder drives off and is released at distance or on
    // the cap — no orphan ticking, ever.
    const bool vehOk = g_svc.veh && ENTITY::DOES_ENTITY_EXIST(g_svc.veh);
    if (!vehOk) {
        StopServiceReset();
        return;
    }
    float d = kSvcDespawnDist + 1.0f;
    if (ready) {
        const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(g_svc.veh, false);
        d = StopDist2D(pp, vp);
    }
    if (d > kSvcDespawnDist || now - g_svc.at > kSvcDepartMs) {
        StopServiceLog("released");
        StopServiceRelease();
        StopServiceReset();
    }
}

// --- the Vehicle page (page 5) and its rows ---
constexpr int32_t kVehicleMenuRows = 4;
int32_t VehicleMenuRowCount() { return kVehicleMenuRows; }
void StopServiceRowValue(int32_t kind, StrBuf& value) {
    if (g_svc.stage == kSvcNone)
        value.Add("Call");
    else if (g_svc.kind != kind)
        value.Add("Busy");
    else if (g_svc.stage == kSvcDepart)
        value.Add("Departing");
    else
        value.Add("En route");
}
// The bound car's ticketed state for the Parking Ticket
// row's value: lookup only — rendering a row never creates
// the record (activation resolves it the plates way instead).
bool VehBoundTicketed() {
    const Vehicle v = g_vehBind.veh;
    if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) return false;
    char plate[16];
    plate[0] = '\0';
    if (!VehPlateOf(v, plate, int32_t(sizeof(plate)))) return false;
    // G-D4: the bound car's OWN record (plate + its model) —
    // a plate-twin's ticketed state must not light this row.
    const int32_t slot =
        VehRecFindFor(plate, uint32_t(ENTITY::GET_ENTITY_MODEL(v)));
    return slot >= 0 && g_vehRecs[slot].vehTicketed;
}
// Parking Ticket (VST-09, option A — auto-pick): one press
// files the generic parking citation on the bound car,
// through the callout scene's own filing block (kCoActTicketVeh
// in callouts.cpp) lifted onto the Vehicle page: resolve the
// plate's record, take CalloutFindCitation("Parking",
// "Parked"), file with RecFileCitation on the owner's seed.
// The fallbacks are the callout's, word for word: no owner
// seed -> the windshield line; the durable filing refused ->
// "Citation not filed." and the car stays unticketed, so the
// row can be tried again. A filed (or windshield) ticket
// marks the record, and the row then refuses a second ticket
// this session (PC's vehiclesTicketedForParking). Guards
// ahead of the filing, PC translated: the live stop's car is
// refused (the stop's own Issue Ticket is the verb there),
// and emergency models are exempt — VehicleModelKey's fleet
// table, the test ToolsEmergencyVehicle gates on. No
// notepad/anim in v1 (unproven on this port; the callout
// precedent files by feed notification alone).
void VehParkingTicket() {
    const Vehicle v = g_vehBind.veh;
    if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) {
        Notify("Ticket unavailable");
        return;
    }
    if (VehBindCoupled()) {
        Notify("Use Issue Ticket on the stop for this car");
        return;
    }
    if (VehicleModelKey(uint32_t(ENTITY::GET_ENTITY_MODEL(v)))) {
        Notify("Emergency vehicle - exempt");
        return;
    }
    char plate[16];
    plate[0] = '\0';
    if (!VehPlateOf(v, plate, int32_t(sizeof(plate)))) {
        // No plate, no record: the ticket can only be the
        // windshield kind, and with no record to mark, the
        // session cannot remember it either.
        Notify("Ticket written on the windshield.");
        StopLogCp("ticket=parking windshield noplate");
        return;
    }
    // G-D4: existed / the record are about THIS car (plate +
    // model) — a same-plate record for another model neither
    // suppresses this car's creation binding nor lends it a
    // ticketed state.
    const uint32_t vehModel = uint32_t(ENTITY::GET_ENTITY_MODEL(v));
    const bool existed = VehRecFindFor(plate, vehModel) >= 0;
    const int32_t vslot = VehRecSlotFor(plate, vehModel);
    // G-D1 creation binding: a record first created here for a
    // car with a seated driver files on that driver-as-owner
    // (unless stolen); an existing record keeps its owner —
    // the stop binding is the only rebind point.
    if (!existed) VehRecBindSlotVehicleDriver(vslot, v, false);
    VehRec& rec = g_vehRecs[vslot];
    if (rec.vehTicketed) {
        Notify("You have already given that vehicle a parking ticket");
        return;
    }
    const int32_t idx = CalloutFindCitation("Parking", "Parked");
    if (idx >= 0 && rec.ownerSeed) {
        if (RecFileCitation(rec.ownerSeed, idx, -1)) {
            rec.vehTicketed = true;
            Notify("Ticket filed on the vehicle owner.");
            StopLogCp("ticket=parking filed");
        } else {
            // The callout's G-09 Shape B wording: the durable
            // filing refused — reported plainly, never as a
            // windshield ticket, and the car stays unticketed.
            Notify("Citation not filed.");
            StopLogCp("ticket=parking refused");
        }
    } else {
        rec.vehTicketed = true;
        Notify("Ticket written on the windshield.");
        StopLogCp("ticket=parking windshield");
    }
}
void VehicleMenuRow(int32_t row, const char*& label, StrBuf& value) {
    switch (row) {
        case 0: {
            label = "Search Vehicle";
            int32_t n = 0;
            const uint32_t sm = VehSearchedMask();
            for (int32_t i = 0; i < kSearchAreaCount; ++i)
                if (sm & (1u << i)) ++n;
            value.Num(n);
            value.Add(" of 5 searched");
            break;
        }
        case 1:
            label = "Tow Service";
            StopServiceRowValue(1, value);
            break;
        case 3:
            label = "Parking Ticket";
            value.Add(VehBoundTicketed() ? "Filed" : "Issue");
            break;
        default:
            label = "Vehicle Insurance";
            StopServiceRowValue(2, value);
            break;
    }
}
void VehicleMenuActivateRow(int32_t row) {
    if (row == 0) {
        g_menu.page = 6; // the compartment sub-page
        g_menu.row = 0;
    } else if (row == 1) {
        VehServiceRequest(1);
    } else if (row == 2) {
        VehServiceRequest(2);
    } else if (row == 3) {
        VehParkingTicket();
    }
}
void VehicleMenuFooter(StrBuf& out) {
    out.Add("Vehicle services - tow and insurance need the driver out");
}

// The vehicle-menu tick, from PulloverTick after the plain
// openers' ticks: the combo window's resolution, and nothing
// else. Section 20 originally also posted a standing prompt in
// the zone ("~INPUT_FRONTEND_RIGHT~ + A Vehicle menu") —
// StarkillerVv killed it in section 25 ("should not show veh
// search combo on top of the screen"): the combo still works,
// it is just never advertised. The walk-up's "Speak with
// driver" prompt is a different prompt and still stands.
// No punch on the combo (section 25): while a Right + A arm is
// pending, the A the combo waits for must not reach the game
// as a melee attack. On this pad the accept button IS the
// melee button positionally, so every frame of the arm the
// melee actions are disabled in both groups — the canonical
// ids (140/141/142, the menu capture's own set) and their
// legacy aliases (263/264; dev_ng documents the rename, and
// which alias the port binds is not decidable from the
// headers — disabling an unbound id is a no-op). The scope is
// exactly the arm: no arm, no suppression. Shared by the
// coupled arm's tick and the standalone arm's (section 20
// addendum) — suppression lands the frame the arm is created,
// before any A edge can be polled. The frame the combo
// resolves into the Vehicle menu, the menu capture takes over
// (it carries the canonical melee set itself).
void StopComboSuppressMelee() {
    PAD::DISABLE_CONTROL_ACTION(0, kCtrlMeleeLight, true);
    PAD::DISABLE_CONTROL_ACTION(2, kCtrlMeleeLight, true);
    PAD::DISABLE_CONTROL_ACTION(0, kCtrlMeleeHeavy, true);
    PAD::DISABLE_CONTROL_ACTION(2, kCtrlMeleeHeavy, true);
    PAD::DISABLE_CONTROL_ACTION(0, kCtrlMeleeAlternate, true);
    PAD::DISABLE_CONTROL_ACTION(2, kCtrlMeleeAlternate, true);
    PAD::DISABLE_CONTROL_ACTION(0, kCtrlMeleeAttack1, true);
    PAD::DISABLE_CONTROL_ACTION(2, kCtrlMeleeAttack1, true);
    PAD::DISABLE_CONTROL_ACTION(0, kCtrlMeleeAttack2, true);
    PAD::DISABLE_CONTROL_ACTION(2, kCtrlMeleeAttack2, true);
}
void StopVehicleTick(Ped ped, bool ready) {
    if (g_menu.open || CompShellOpen() || g_place.active) {
        g_stopRightArmAt = 0;
        g_stopRightArmSolo = false;
        g_stopRightArmVeh = 0;
        return;
    }
    const int32_t now = MISC::GET_GAME_TIMER();
    if (g_stopRightArmAt && g_stopRightArmSolo) {
        // A standalone arm (section 20 addendum): its
        // resolution lives in StopVehicleSoloTick, which runs
        // earlier in PulloverTick — this tick only keeps the
        // punch suppression up for its window.
        StopComboSuppressMelee();
        return;
    }
    if (g_stopRightArmAt) {
        StopComboSuppressMelee();
        if (StopPadJust(kCtrlAccept) && StopSearchContext(ped, ready)) {
            // Right + A inside the window: the Vehicle page
            // opens (bound to the stop car) and the plain
            // opener never fires.
            g_stopRightArmAt = 0;
            g_stopRightArmVeh = 0;
            VehPageBindTo(g_stop.veh);
            g_menu.open = true;
            g_menu.page = 5;
            g_menu.row = 0;
            MenuCaptureInput();
            return;
        }
        if (now - g_stopRightArmAt >= kStopComboWindowMs) {
            // The lapse: the deferred plain opener fires, if its
            // context still holds — the ~250 ms defer is the
            // combo's price, paid only inside this zone. The ped
            // form lands on the ped page; the window form lands
            // on the Traffic Stop page (its section 25 landing,
            // restored by section 28 after the 25.4 swap had the
            // lapse retire the arm unopened).
            const bool pedPage = g_stopRightArmPed;
            g_stopRightArmAt = 0;
            g_stopRightArmVeh = 0;
            if (pedPage && (StopPedContext(ped, ready) ||
                            StopSeatedCustodyContext(ped, ready))) {
                g_menu.open = true;
                g_menu.page = 4;
                g_menu.row = 0;
                MenuCaptureInput();
            } else if (!pedPage && StopWalkupContext(ped, ready)) {
                g_menu.open = true;
                g_menu.page = 11;
                g_menu.row = 0;
                MenuCaptureInput();
            }
            return;
        }
    }
}
// ----- the standalone arm (section 20 addendum) -----------------------------
// The combo, decoupled: on duty, on foot, beside ANY vehicle,
// D-pad Right arms the same 250 ms window and A inside it
// opens the Vehicle page bound to THAT vehicle — no stop
// required. The arm is the LAST claimant on the press, by
// construction: this tick runs at PulloverTick's head (before
// the phase machinery), and it stands down for every context
// that owns D-pad Right ahead of it — the walk-up and ped
// contexts (whose own ticks arm/open the coupled forms later
// in the frame), the duty point, the garage prompt, custody,
// the callout page and the checkpoint prompt (the same Holds
// family DoorLock yields over). DoorLock itself keeps its
// press: it runs earlier in Run and the arm is inert unless A
// follows, so a door toggle by a car costs nothing — the same
// coexistence the coupled arm has always had. The lapse of a
// standalone arm retires silently: no plain opener was
// deferred, there is nothing to fire. The tick also owns the
// binding's release: pages 5/6 closed (or never opened) means
// no binding — the next combo always binds fresh.
constexpr float kVehProbeRadius = 4.0f; // GET_CLOSEST_VEHICLE
    // probe radius: a margin over the zone's kPedRange so the
    // 2D verify below, not the probe's own measure, decides
Vehicle StopVehicleCandidate(Ped ped) {
    if (!g_sn.closestVeh) return 0;
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
    // The original's own call shape (flags 71, StopAcquire's
    // fan): the closest vehicle to the officer.
    const Vehicle v =
        VEHICLE::GET_CLOSEST_VEHICLE(pp, kVehProbeRadius, 0, 71);
    if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) return 0;
    if (g_svc.stage != kSvcNone && v == g_svc.veh) return 0;
    const Vector3 vp = ENTITY::GET_ENTITY_COORDS(v, false);
    if (StopDist2D(pp, vp) <= kPedRange) return v;
    // The long-vehicle band (2026-11-14, his report: after
    // the Money Truck pursuit, at the Stockade, "no menu
    // open"): the centre measure above is the refusal — a
    // Stockade's centre sits ~3.4 m from its rear bumper,
    // beyond kPedRange, so an officer standing at the rear
    // half of ANY vehicle longer than ~6 m is outside the
    // zone however close to its body he stands, the probe
    // (4.0 m) finds the truck and the verify refuses it,
    // and neither the solo arm nor a driver contact can
    // ever bind it there. (No ownership residue is
    // involved: the solo path reads no callout/pursuit
    // state, and the contact exclusions — CalloutVehOwned
    // on the zeroed scene, PursuitVehOwned on the closed
    // g_pu — both clear at their endings.) The band: within
    // 1.0 m of the vehicle's own box — GET_MODEL_DIMENSIONS,
    // the backup park-point idiom, model x = right / y =
    // forward about the box centre — also counts as beside
    // it. The centre test stands untouched, so every car
    // the zone already serves behaves exactly as shipped;
    // the band adds only the body of a long vehicle (and a
    // hand's breadth at a short car's caps).
    ProbePhase2Natives();
    if (!g_p2n.modelDims) return 0;
    Vector3 mn, mx;
    MISC::GET_MODEL_DIMENSIONS(
        uint32_t(ENTITY::GET_ENTITY_MODEL(v)), &mn, &mx);
    const float hx = (mx.x - mn.x) * 0.5f;
    const float hy = (mx.y - mn.y) * 0.5f;
    if (hx <= 0.0f || hy <= 0.0f) return 0;
    const float cox = (mn.x + mx.x) * 0.5f;
    const float coy = (mn.y + mx.y) * 0.5f;
    const float hRad = ENTITY::GET_ENTITY_HEADING(v) *
                       0.017453292f;
    const float fx = DoorSin(hRad), fy = DoorCos(hRad);
    const float rx = fy, ry = -fx; // the right axis
    const float cxp = vp.x + rx * cox + fx * coy;
    const float cyp = vp.y + ry * cox + fy * coy;
    const float dx = pp.x - cxp, dy = pp.y - cyp;
    const float along = dx * fx + dy * fy;
    const float across = dx * rx + dy * ry;
    const float ax = (along < 0.0f ? -along : along) - hy;
    const float ay = (across < 0.0f ? -across : across) - hx;
    const float ox = ax > 0.0f ? ax : 0.0f;
    const float oy = ay > 0.0f ? ay : 0.0f;
    if (ox * ox + oy * oy > 1.0f) return 0; // > 1.0 m off the box
    return v;
}
bool StopVehicleSoloContext(Ped ped, bool ready, Vehicle& out) {
    out = 0;
    if (!ready || !g_core.onDuty) return false;
    if (g_place.active) return false;
    ProbePhase2Natives();
    if (!g_p2n.inAnyVeh) return false;
    if (PED::IS_PED_IN_ANY_VEHICLE(ped, false)) return false;
    Vehicle cand = StopVehicleCandidate(ped);
    if (!cand) return false;
    // A stop in phase 1 owns its target already: its own combo
    // arms when the car settles (phase 2). Binding it early as
    // "standalone" would split the car's search state from the
    // stop's before the stop even starts.
    if (cand == g_stop.veh && g_stop.phase == 1) return false;
    out = cand;
    return true;
}
void StopVehicleSoloTick(Ped ped, bool ready) {
    // The binding's release: the Vehicle page is not up, so
    // nothing is bound. (The combo's resolution opens the page
    // in this same call, below — the release runs first and
    // only ever clears a PREVIOUS binding.)
    if (g_vehBind.veh &&
        !(g_menu.open && (g_menu.page == 5 || g_menu.page == 6))) {
        g_vehBind.veh = 0;
        g_vehBind.plate[0] = '\0';
        g_vehBind.memSlot = -1;
    }
    if (g_menu.open || CompShellOpen() || g_place.active) {
        if (g_stopRightArmSolo) {
            g_stopRightArmAt = 0;
            g_stopRightArmSolo = false;
            g_stopRightArmVeh = 0;
        }
        return;
    }
    const int32_t now = MISC::GET_GAME_TIMER();
    if (g_stopRightArmAt) {
        if (!g_stopRightArmSolo) return; // a coupled arm: the
            // walk-up/ped ticks own its press and StopVehicleTick
            // resolves it, exactly as shipped
        StopComboSuppressMelee();
        if (StopPadJust(kCtrlAccept)) {
            // A inside the window: open the Vehicle page on
            // the armed car, if the officer is still beside it.
            const Vehicle cand = g_stopRightArmVeh;
            g_stopRightArmAt = 0;
            g_stopRightArmSolo = false;
            g_stopRightArmVeh = 0;
            Vehicle still = 0;
            if (cand && StopVehicleSoloContext(ped, ready, still) &&
                still == cand) {
                VehPageBindTo(cand);
                g_menu.open = true;
                g_menu.page = 5;
                g_menu.row = 0;
                MenuCaptureInput();
            }
            return;
        }
        if (now - g_stopRightArmAt >= kStopComboWindowMs) {
            g_stopRightArmAt = 0; // the silent lapse
            g_stopRightArmSolo = false;
            g_stopRightArmVeh = 0;
        }
        return;
    }
    if (!StopPadJust(kCtrlRight)) return;
    // The press is unclaimed only if no earlier context holds:
    // the stop's two plain contexts first (their ticks fire
    // later this same frame and must see the press untouched),
    // then the named Right owners DoorLock already yields over.
    if (StopWalkupContext(ped, ready) || StopPedContext(ped, ready) ||
        StopSeatedCustodyContext(ped, ready))
        return;
    if (DutyPointHolds() || GaragePromptHolds() || CustodyHolds() ||
        CalloutHolds() || ChkPromptHolds())
        return;
    Vehicle cand = 0;
    if (!StopVehicleSoloContext(ped, ready, cand)) return;
    g_stopRightArmAt = now;
    g_stopRightArmPed = false;
    g_stopRightArmVeh = cand;
    g_stopRightArmSolo = true;
}
void StopPedTick(Ped ped, bool ready) {
    if (g_menu.open || CompShellOpen() || g_place.active)
        return;
    // The opener fires on the standing context OR the
    // seated-custody context (the driver placed in the patrol
    // car: the page opens so its Custody row can be reached —
    // the standing-only rows keep their own context gates).
    if (!StopPedContext(ped, ready) &&
        !StopSeatedCustodyContext(ped, ready)) return;
    CornerHintPost("~INPUT_FRONTEND_RIGHT~ Speak with driver");
    if (StopPadJust(kCtrlRight)) {
        // The vehicle-menu zone defers this press into the
        // Right + A combo window too (section 20): A opens the
        // Vehicle page, the lapse opens this page.
        if (StopNearStopCar(ped, ready)) {
            g_stopRightArmAt = MISC::GET_GAME_TIMER();
            g_stopRightArmPed = true;
            g_stopRightArmVeh = g_stop.veh;
            g_stopRightArmSolo = false;
            return;
        }
        g_menu.open = true;
        g_menu.page = 4;
        g_menu.row = 0;
        MenuCaptureInput();
    }
}

// ----- Pullover menu page (page 3) --------------------------------------------
// The stop-management menu's only page: the core rows (Target /
// Status / End Stop — the original's menu release) plus the
// Custom Pullover layer's rows (section 12): the three
// destination modes (Follow / Mimic / Mark Position) and the
// four persisted Behaviour knobs. A fresh stop always starts in
// pure core behavior; every layer row is a per-stop opt-in or a
// settings edit on top of it. The walk-up interaction block
// (sections 17–19) does NOT live here anymore: it sat on this
// page until section 21 moved it to a Driver subpage, and
// section 25 extracted that subpage into the Traffic Stop menu
// (its own menu, below) — so this page is back to its flat 10
// rows in every phase, and the stop has two End Stop doors
// (this page's row 9 and the Traffic Stop page's Let Go).
constexpr int32_t kPulloverMenuRows = 6; // FIX11: the four
// Behaviour knobs are dead (Follow Dist. / Follow Style /
// Mimic Side / Reposition) — the PC shape has no knob for
// any of them; End Stop moves 9 -> 5.
int32_t PulloverMenuRowCount() { return kPulloverMenuRows; }
void PulloverMenuRow(int32_t row, const char*& label, StrBuf& value) {
    switch (row) {
        case 0: {
            label = "Target";
            const char* n = nullptr;
            if (g_stop.veh && ENTITY::DOES_ENTITY_EXIST(g_stop.veh))
                n = VehicleModelName(
                    uint32_t(ENTITY::GET_ENTITY_MODEL(g_stop.veh)));
            value.Add(n ? n : "-");
            break;
        }
        case 1: {
            label = "Status";
            if (g_stop.phase == 1) {
                if (g_stop.cpMode == kCpModeFollow &&
                    g_stop.followState == 0)
                    value.Add("Following you");
                else if (g_stop.parkKind == kParkMarker)
                    value.Add("To marker");
                else if (g_stop.parkKind == kParkBehind)
                    value.Add("Parking behind you");
                else
                    value.Add("Pulling over");
            } else if (g_stop.hardStop) {
                value.Add("Stopped (held)");
            } else if (g_stop.cpMode == kCpModeMimic) {
                value.Add("Stopped - mimic");
            } else if (g_stop.cpMode == kCpModeFollow &&
                       g_stop.followState == 2) {
                value.Add("Stopped - behind you");
            } else if (g_stop.cpMode == kCpModeFollow) {
                value.Add("Stopped - follow on");
            } else if (g_stop.cpMode == kCpModeMarker) {
                value.Add("Stopped - marker");
            } else {
                value.Add("Stopped");
            }
            break;
        }
        case 2:
            label = "Follow";
            value.Add(!g_sn.driveToCoord
                          ? "Unavailable"
                          : g_stop.cpMode == kCpModeFollow ? "On"
                                                            : "Off");
            break;
        case 3:
            label = "Mimic";
            value.Add(!g_sn.driveToCoord
                          ? "Unavailable"
                          : g_stop.cpMode == kCpModeMimic ? "On"
                                                           : "Off");
            break;
        case 4:
            label = "Mark Position";
            value.Add(g_stop.cpMode == kCpModeMarker ? "Marked"
                                                     : "Place");
            break;
        case 5:
            label = "End Stop";
            value.Add("Let go");
            break;
        default:
            break;
    }
}
void PulloverMenuActivateRow(int32_t row) {
    switch (row) {
        case 2: StopCpSetFollow(g_stop.cpMode != kCpModeFollow); break;
        case 3: StopCpSetMimic(g_stop.cpMode != kCpModeMimic); break;
        case 4: StopPlaceBegin(); break;
        case 5: StopEnd(kStopLetGo); break;
        default: break;
    }
}
void PulloverMenuAdjustRow(int32_t row, int32_t dir) {
    (void)dir; // FIX11: the knob rows are deleted; only the
               // Follow/Mimic toggles remain, and they ignore dir.
    switch (row) {
        case 2: StopCpSetFollow(g_stop.cpMode != kCpModeFollow); break;
        case 3: StopCpSetMimic(g_stop.cpMode != kCpModeMimic); break;
        default:
            break;
    }
}
void PulloverMenuFooter(StrBuf& out) {
    if (g_stop.cpMode == kCpModeFollow)
        out.Add("Suspect following you - stop and he parks behind you");
    else if (g_stop.cpMode == kCpModeMimic)
        out.Add("Suspect mimicking your position");
    else if (g_stop.cpMode == kCpModeMarker)
        out.Add("Suspect parks at the marked position");
    else if (g_stop.phase == 2)
        out.Add("Driver stopped - hold horn at a red light to make "
                "him run it, End Stop releases");
    else
        out.Add("Vehicle is pulling over");
}

// ----- Traffic Stop menu (pages 11 + 12 + 23) ---------------------------------
// Section 25 (StarkillerVv, 2026-10-18: "Driver tab renamed
// traffic stop. The page should be its own menu and add let go
// at the bottom of the page also regroup driver infos under
// info sub page"): the walk-up interaction block's third home.
// Sections 17–19 stacked it onto the Pullover page; section 21
// moved it to that menu's Driver subpage (page 7 — retired by
// this section, never reassigned); now it is its OWN
// independent menu (family 5), under the same context
// discipline as the others, and MenuTick closes it outright if
// the Stopped state passes under it. Its OPENER moved twice on
// 2026-10-19: to LB + D-pad Left (StarkillerVv: "Swap pullover
// menu for lb+ left dpad", section 25.4), then back to D-pad
// Right the same day (StarkillerVv: "Return traficstop menu
// to dpad right. Lb+dpad left is for pullover menu", section
// 28 — the chord opens the stop-management Pullover page
// instead) — see StopWalkupTick and Run's opener chain.
//
// The main page (11) holds the driver ACTIONS, in the block's
// own order: Request ID, the Breathalyzer and the Drug Swab
// (the same shared cores the ped menu's Tests subpage runs, on
// the same stop-scoped impairment state), the offence picker +
// Issue Ticket pair, Order Out (the bridge to the Stop The Ped
// menu), the Ask Questions entry (section 26 — the Questions
// subpage, page 23), the Info entry — and Let Go LAST, at the
// bottom of the page (his words): the stop's second End Stop
// door, same kStopLetGo end as the Pullover page's row 9. The
// Info subpage (12) holds the SEVEN persona readouts regrouped
// (Driver / License / Wanted / Citations / Times Stopped /
// Insurance / Registration) through the one shared
// implementation, read-only. Every action keeps its section
// 17/18/19 press-time gate — the walk-up context — exactly as
// in both previous homes; the move changed the layout and the
// menu topology, never a context, a core, or a gate. The menu
// exists only while the stop is Stopped.
constexpr int32_t kTrafficStopMenuRows = 9;
constexpr int32_t kTsQuestionCount = 8; // section 26's set
                                        // (8th: the firearm
                                        // question, 2026-10-30)
bool TrafficStopPageAvailable() {
    return g_stop.phase == 2 || ContactWindowLive();
}
int32_t TrafficStopMenuRowCount() { return kTrafficStopMenuRows; }
void TrafficStopMenuRow(int32_t row, const char*& label, StrBuf& value) {
    switch (row) {
        case 0:
            label = "Request ID";
            value.Add(SubIdRequested() ? "Requested" : "Request");
            break;
        case 1:
            label = "Breathalyzer";
            if (SubBreathDone()) StopBacText(SubImpairBac(), value);
            else value.Add("Test");
            break;
        case 2:
            label = "Drug Swab";
            value.Add(SubSwabDone()
                          ? (SubImpairDrugs() ? "Positive" : "Negative")
                          : "Test");
            break;
        case 3:
            StopOffenceRow(label, value);
            break;
        case 4:
            StopIssueTicketRow(label, value);
            break;
        case 5:
            // Order Out (section 18): the bridge to the Stop
            // The Ped menu — after it, the ped context owns
            // D-pad Right and this page's window actions are
            // behind their context again.
            label = "Order Out";
            value.Add(!g_sn.leaveVeh ? "Unavailable"
                      : SubjectOrderedOut() ? "Ordered"
                                            : "Order");
            break;
        case 6: {
            // The Ask Questions entry (section 26): the
            // questioning subpage. The value counts the asks so
            // far at this stop once any question has been put.
            label = "Ask Questions";
            int32_t asked = 0;
            for (int32_t i = 0; i < kTsQuestionCount; ++i)
                if (SubAskMask() & (1u << i)) ++asked;
            if (asked) {
                value.Num(asked);
                value.Add(" asked");
            } else {
                value.Add("Open");
            }
            break;
        }
        case 7: {
            // The Info entry: the seven readouts' subpage. The
            // value names the driver once his ID is in at this
            // stop (the old Driver entry row's habit).
            label = "Info";
            PersonaRec* p =
                SubIdRequested() ? SubjectPersona() : nullptr;
            if (p) StopDriverName(*p, value);
            else value.Add("Open");
            break;
        }
        case 8:
            // Let Go (section 25): the End Stop, at the bottom
            // of the page — the same kStopLetGo end the
            // stop-management page's End Stop row runs.
            label = "Let Go";
            value.Add("End stop");
            break;
        default:
            break;
    }
}
void TrafficStopMenuActivateRow(int32_t row) {
    switch (row) {
        case 0: StopRequestId(); break;
        case 1: StopBreathalyzerWindow(); break;
        case 2: StopDrugSwabWindow(); break;
        case 3: StopToggleOffence(); break;
        case 4: StopIssueTicket(); break;
        case 5: StopOrderOut(); break;
        case 6:
            // The Questions subpage (section 26): the
            // questioning page inside the Traffic Stop menu —
            // B walks back here (MenuTick's page-23 intercept;
            // the return target is recorded, as the ped
            // page's entry records its own).
            g_menu.qReturnPage = 11;
            g_menu.qReturnRow = 6;
            g_menu.page = 23;
            g_menu.row = 0;
            break;
        case 7:
            // The Info subpage (the Vehicle -> Search entry
            // pattern): the readouts' own page inside the
            // Traffic Stop menu.
            g_menu.page = 12;
            g_menu.row = 0;
            break;
        case 8:
            // Let Go: the stop's End Stop (kStopLetGo) — or,
            // under a contact, the binding's own release: no
            // stop exists to end and nothing was ever tasked.
            if (g_contact.active) ContactLetGo();
            else StopEnd(kStopLetGo);
            break;
        default: break;
    }
}
void TrafficStopMenuAdjustRow(int32_t row, int32_t dir) {
    if (row == 3) StopOffenceCycle(dir);
}
void TrafficStopMenuFooter(StrBuf& out) {
    out.Add("At the window - ID, tests, citation, order out");
}

// ----- Traffic Stop Info subpage (page 12) -------------------------------------
// The seven driver readouts, regrouped under Info (section
// 25): the one shared implementation the ped menu's Info
// subpage (page 24, the section 18 amendment) renders the
// same block through — Driver / License / Wanted /
// Citations / Times Stopped / Insurance / Registration, all
// behind the same stop-scoped "Not requested" reveal. Read-
// only: no activate, no adjust (MenuTick gives the page no
// dispatch). X-13: the stop's latched occupants append one
// row each below the seven (StopReadoutRow's rows 7+).
constexpr int32_t kTrafficStopInfoRows = 7; // the driver
// readouts; X-13 appends one row per latched occupant
int32_t TrafficStopInfoRowCount() {
    return kTrafficStopInfoRows + StopOccupantRowCount();
}
void TrafficStopInfoRow(int32_t row, const char*& label, StrBuf& value) {
    StopReadoutRow(row, label, value);
}
void TrafficStopInfoFooter(StrBuf& out) {
    out.Add("Driver info - request ID to reveal the record");
}

// ----- Traffic Stop Questions subpage (page 23) --------------------------------
// Section 26 (StarkillerVv, 2026-10-19: "Should be able to ask
// questions also in the traficstop menu"): the questioning the
// Stop The Ped page's single cycling Question row (section 18)
// could not hold — a page of its own inside the Traffic Stop
// menu, one question per row, A asks. The set is Stop The
// Ped's traffic-stop question topics (LSPDFR 0.4.9's own
// pullover has no questioning layer to mine — its stop is
// request-ID and citation only, PULLOVER-MINING.md): where are
// you coming from / where are you headed / do you know why I
// stopped you / anything illegal in the vehicle / have you
// been drinking / have you taken anything / whose vehicle is
// this.
//
// The answers are READ off the stop, never rolled for the
// question: the section 18 impairment truth (rolled once,
// here as at the first test), the persona (licence aside,
// wanted and the record's contraband categories), the section
// 19 offence evidence, the search/frisk finds SO FAR, and the
// plate cache's vehicle record for ownership. Flavor picks
// (origin / destination) derive from the two model hashes —
// fixed for the life of the stop — so a re-asked question
// answers word-for-word the same, and nothing here can
// contradict a test, a readout or the computer. A drunk
// driver (BAC at/over the limit) slurs his flavor answers, a
// wanted driver dodges, and a driver with contraband aboard
// over-denies the illegal-items question until a find makes
// it moot. Asking is flavor + record only, like section 18's
// questions: it moves no state but the askMask that remembers
// he was asked.
//
// The firearm question (the 2026-10-30 design addition)
// reads the persona's firearm traits under this same idiom —
// no second honesty system, no per-ask roll: a licensed
// carrier answers truthfully; an unlicensed carrier
// over-denies in the contraband form (the thing he carries
// denied until a find makes it moot — no firearm find state
// exists, so the denial stands for the stop); a wanted
// driver dodges in the wanted form, licence or not.
//
// Amendment (StarkillerVv, 2026-10-19: "Questions text
// should be way bigger and should have the same page/choices
// on Ped stop"): the page renders ENLARGED through DrawMenu's
// page-23 terms (rows 0.42, the fit proof in DrawMenu), and
// the Stop The Ped page carries an Ask Questions entry to
// this same page — same set, same derivation, B returning to
// whichever page opened it (PHASE3-PULLOVER.md section 26).
constexpr const char* kTsQuestions[kTsQuestionCount] = {
    "Where are you coming from?", "Where are you headed?",
    "Do you know why I stopped you?",
    "Anything illegal in the vehicle?", "Have you been drinking?",
    "Have you taken anything?", "Whose vehicle is this?",
    "Is there a firearm in the vehicle?"};
// Section 18's destination set, verbatim — the same driver
// asked at the ped gives the same answers he gives here.
constexpr const char* kTsFromAnswers[5] = {
    "\"Just coming from home.\"", "\"From work - just finished.\"",
    "\"A friend's place.\"", "\"The shops, back that way.\"",
    "\"Been visiting family.\""};
constexpr const char* kTsToAnswers[5] = {
    "\"Just heading home.\"", "\"On my way to work.\"",
    "\"Going to see a friend.\"", "\"Running a few errands.\"",
    "\"Headed to the shops.\""};
bool StopStrEq(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}
int32_t TrafficStopQuestionsRowCount() { return kTsQuestionCount; }
void TrafficStopQuestionsRow(int32_t row, const char*& label,
                               StrBuf& value) {
    label = kTsQuestions[row];
    value.Add(SubAskMask() & (1u << row) ? "Asked" : "Ask");
}
void TrafficStopQuestionsFooter(StrBuf& out) {
    out.Add("Ask the driver - his answers follow his record");
}
// The vehicle-search finds the illegal-items answer reads,
// for the question's subject: the stop's own vehFoundMask
// while coupled; under a contact, the Vehicle page's finds if
// the contact's car is the bound car, else the plate-keyed
// session memory's (section 20 addendum) — the same record
// the page itself would show for this car.
uint32_t SubjectVehFoundMask() {
    if (!g_contact.active) return g_stop.vehFoundMask;
    const Vehicle v = g_contact.veh;
    if (!v) return 0;
    if (v == g_vehBind.veh) return VehFoundMask();
    char plate[16];
    plate[0] = '\0';
    VehPlateOf(v, plate, int32_t(sizeof(plate)));
    for (int32_t i = 0; i < kVehSearchMemCap; ++i) {
        const VehSearchMem& m = g_vehSearchMem[i];
        if (m.plate[0] && PlateEq(m.plate, plate)) return m.found;
    }
    return 0;
}
// The answer to question q, composed from the stop's truths
// (see the section header): the caller has already rolled the
// impairment truth and passed the walk-up gate.
void StopQuestionAnswer(int32_t q, StrBuf& out) {
    PersonaRec* p = SubjectPersona();
    const bool known = p && p->ready;
    const bool wanted = known && p->wanted != 0;
    const bool drunk = SubImpairBac() >= 8;
    // Flavor derivation: the stop car's model and the driver's
    // model — both fixed at StopBegin, so the picks are stable
    // for the whole stop without a stored roll.
    const uint32_t seed =
        SubjectLogModel() ^
        uint32_t(ENTITY::GET_ENTITY_MODEL(SubjectPed()));
    switch (q) {
        case 0: // coming from
            if (wanted)
                out.Add("\"Just... around. Why - am I in trouble?\"");
            else if (drunk)
                out.Add("\"From the bar back there. I mean - a "
                        "friend's place.\"");
            else
                out.Add(kTsFromAnswers[int32_t(seed % 5u)]);
            break;
        case 1: // headed
            if (wanted) out.Add("\"Home. Can I go now?\"");
            else if (drunk) out.Add("\"Home... not far. I think.\"");
            else out.Add(kTsToAnswers[int32_t((seed >> 4) % 5u)]);
            break;
        case 2: { // why stopped
            if (SubOffenceMask()) {
                out.Add("\"Yeah... I know why. Sorry, officer.\"");
                break;
            }
            bool detected = false;
            for (int32_t i = 0; i < kOffenceCount; ++i)
                if (kOffences[i].evidence != kOffAsserted &&
                    StopOffenceDetected(i)) {
                    detected = true;
                    break;
                }
            if (detected)
                out.Add("\"Something I did back there... I guess.\"");
            else if (wanted)
                out.Add("\"I don't know. Is something wrong?\"");
            else
                out.Add("\"No idea, officer. Did I do something?\"");
            break;
        }
        case 3: // illegal items
            if (SubjectVehFoundMask())
                out.Add("\"You found it in the car already. "
                        "There's nothing else.\"");
            else if (SubFriskFound())
                out.Add("\"You found it on me. That's all I had.\"");
            else if (known && p->contraband != 0)
                // Aboard but not yet found: the over-denial.
                out.Add("\"No. Why would there be? There's "
                        "nothing in there.\"");
            else if (wanted)
                out.Add("\"No! Nothing. Search it if you want.\"");
            else
                out.Add("\"No, officer. Nothing illegal.\"");
            break;
        case 4: // drinking — section 18's own three answers
            if (SubImpairBac() >= 8)
                out.Add("\"I only had a couple...\"");
            else if (SubImpairBac() > 0)
                out.Add("\"Just one beer, earlier.\"");
            else
                out.Add("\"No, officer. Nothing.\"");
            break;
        case 5: // drugs
            if (SubImpairDrugs()) {
                if (SubSwabDone())
                    out.Add("\"Your swab already told you, "
                            "didn't it.\"");
                else
                    out.Add("\"No. ...Why, do I look high?\"");
            } else {
                out.Add("\"No, officer. Never touch the stuff.\"");
            }
            break;
        case 7: // firearm in the vehicle — the persona's
            // firearm traits under the section's own overlays,
            // in the illegal-items question's precedence: the
            // over-denial (unlicensed carry) first, then the
            // wanted dodge, then the truths.
            if (known && p->carries != 0 &&
                p->firearmLicensed == 0)
                // Aboard but unlicensed: the over-denial.
                out.Add("\"No. Why would there be? I don't "
                        "have anything like that.\"");
            else if (wanted)
                out.Add("\"No! Nothing. Search it if you "
                        "want.\"");
            else if (known && p->carries != 0)
                // A licensed carrier answers truthfully.
                out.Add("\"Yes - there's a pistol in the "
                        "glovebox. It's licensed, officer.\"");
            else
                out.Add("\"No, officer. No firearms.\"");
            break;
        default: { // whose vehicle (q 6, and the clamp's floor)
            char ownerBuf[96];
            ownerBuf[0] = '\0';
            bool stolen = false;
            if (!StopQuestionVehicleOwner(ownerBuf,
                                          int32_t(sizeof(ownerBuf)),
                                          stolen)) {
                out.Add("\"It's mine, officer.\"");
            } else if (stolen) {
                out.Add("\"I borrowed it. From a friend - he "
                        "won't mind.\"");
            } else if (known) {
                StrBuf mine;
                StopDriverName(*p, mine);
                if (StopStrEq(mine.buf, ownerBuf))
                    out.Add("\"It's mine, officer.\"");
                else {
                    out.Add("\"It belongs to ");
                    out.Add(ownerBuf);
                    out.Add(" - I'm just borrowing it.\"");
                }
            } else {
                out.Add("\"It's mine, officer.\"");
            }
            break;
        }
    }
}
// One ask: the question echoes as the officer's feed line,
// the answer follows as the driver's — the feed is the
// conversation, in the plugin's voice (section 18's form).
// The press-time gate is the context the ask is made in
// (section 26 amendment): at the window (driver seated) the
// walk-up gate, with its stop-log diagnosis; at the ped
// (driver ordered out — the Stop The Ped page's entry to
// this same page) the ped context, with section 18's own
// refusal line. The derivation below is one and the same
// for both — StopQuestionAnswer reads the stop's truths,
// never a second set.
void StopAskWindowQuestion(int32_t q) {
    Ped ped = 0;
    const bool ready = PlayerReady(ped);
    if (SubjectOrderedOut()) {
        if (!StopPedContext(ped, ready)) {
            Notify("Questions - stand by the driver");
            return;
        }
    } else if (!StopWalkupGate(ped, ready)) {
        Notify("Questions - step to the driver's window");
        return;
    }
    if (q < 0 || q >= kTsQuestionCount) q = 0;
    StopRollImpairment();
    SubAskMask() |= (1u << q);
    // Both lines are composed here, at the ask (the
    // derivation reads the stop's truths as before), but they
    // POST through the section 26 addendum's queue — one line
    // per frame from PulloverTick — instead of back-to-back
    // in this call: posted together, a later ask retired the
    // standing pair instead of stacking under it.
    StrBuf echo;
    echo.Add("You: ");
    echo.Add(kTsQuestions[q]);
    StopAskFeedPush(echo.buf);
    StrBuf msg;
    msg.Add("Driver: ");
    StopQuestionAnswer(q, msg);
    StopAskFeedPush(msg.buf);
}
void TrafficStopQuestionsActivateRow(int32_t row) {
    StopAskWindowQuestion(row);
}




