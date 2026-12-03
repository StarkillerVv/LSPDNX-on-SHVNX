#!/usr/bin/env python3
"""Extract the pure decision/compose functions from src/dls_mem.cpp
for the host suite. Reads the tree's CURRENT dls_mem.cpp every run
(run.sh invokes it into the build dir), finds the wanted function
definitions, and follows the call closure over functions defined
in the same file, so the suite always tests the shipped source —
never a copied snapshot. File-scope const/constexpr variables the
extracted bodies reference are pulled along. Anything the closure
cannot resolve stays an external reference for main.cpp's stubs
to answer (and the link fails loudly if one is missing)."""
import re
import sys

WANTED = [
    # compose family (legacy + V2) and their helpers' roots
    "DlsComposeHeadTailWords", "DlsComposeLightWords",
    "DlsComposeStageImage", "DlsComposeLightWordsV2",
    "DlsComposeStageImageV2", "DlsStageRateWord",
    "DlsTestItemPhase", "DlsTestPhaseCount",
    # siren runtime pures
    "DlsSirenStep", "DlsSirenApplyLatch", "DlsSirenStateLine",
    # ELS-way tone selection step (2026-11-09)
    "DlsToneStep",
    # horn-hold pick for a tone (2026-11-14): the counter a
    # FAST loop created during an L3 hold is born on —
    # the same table as DlsToneStep's entry counters
    "DlsToneCounterForTone",
    # L3 hold's contrast tone (2026-11-15): the tone the
    # hold sounds for a selection — Yelp, unless the
    # selection is already a yelp, when it sounds
    # Priority. The hold passes this tone through the
    # counter table and the FAST-slot value table above.
    "DlsToneHoldTone",
    # L3 hold arm delay (2026-11-15): the hold arms only
    # once the press has lasted kDlsToneHoldArmMs (500 ms,
    # the game's vanilla tap window) — a shorter press is
    # a pure vanilla tap and never arms; an already-armed
    # press never re-arms
    "DlsToneHoldArmStep",
    # FAST-slot value for a tone (2026-11-15, the 5-tone
    # re-point): the value the set's FAST slot must hold
    # for the tone (loaded value / EXTRA1 / EXTRA2 /
    # no-write) over the shell's resolved copies
    "DlsToneFastValue",
    # siren-off / stand-down reset gate (2026-11-15, the
    # double-honk): the per-tick release fires only when
    # the mod owns live tone state and the horn is not held
    "DlsToneOffResetStep",
    # muted-tap decision (2026-11-10): a tap while the
    # manual mute is on unmutes and resets to Wail
    "DlsMuteTapStep",
    # tone mute gate (2026-11-16): the effective-mute
    # resolution (stage pin over the manual latent, both
    # directions) and the gate that cancels any live tone
    # state under it — the game's FAST case never reads
    # the mute flag, so the flag alone cannot silence a
    # burst; the tone state itself must cancel
    "DlsToneMutedEff", "DlsToneMuteStep",
    # ELS-way burst re-entry wait (2026-11-09 re-entry fix)
    "DlsToneReenterArm", "DlsToneReenterCancel",
    "DlsToneReenterTick",
    # forcer pures
    "DlsForceDecide", "DlsForceLocStep", "DlsForceCacheHit",
    "DlsForceHeaderPlausible",
    # attach (field fills + initial stage)
    "DlsAttach",
    # stage walk + authored-colour query (defined in dls_mem.cpp,
    # declared in dls.h, exercised by the fixture/corpus blocks)
    "DlsStageStep", "DlsModeAuthorsColor",
    # white-lamp colour rule (2026-11-16, the §6.5 full-record
    # fix): the stock-whiteness test and the apply disposition
    # factored out of DlsMemApplyMode, pinned over the whole
    # embedded corpus by the white-lamp battery
    "DlsMemIsWhiteLamp", "DlsColorRuleSkipsLamp",
    # canonical-cluster pick (2026-11-16, BLOCKPICK): the
    # pure candidate arbitration DlsMemBlockFor is built on —
    # pitch-consistency clusters, heap before non-heap, most
    # distinct ids, earliest first record
    "DlsPickBlockIndex",
    # render binding (2026-11-16, the index fix): the pure
    # config-id + stored-index -> physical-id mapping
    # DlsMemSync keys its applies by (fbi/fbi2 store index 1
    # under carcols id 12 — bind probe 495606bf)
    "DlsResolvePhysId",
]

FUNC_DEF = re.compile(
    r"^(?:static\s+)?[A-Za-z_][\w:<>,\s\*&]*?\b([A-Za-z_]\w*)\s*"
    r"\([^;{}]*\)\s*(?:const\s*)?\{", re.M)
VAR_DEF = re.compile(
    r"^(?:static\s+)?(?:const|constexpr)\s+[A-Za-z_][\w:<>,\s\*&]*?"
    r"\b([A-Za-z_]\w*)\s*(?:\[[^\]]*\])*\s*=", re.M)


def find_functions(src):
    funcs = {}
    for m in FUNC_DEF.finditer(src):
        name = m.group(1)
        if name in ("if", "for", "while", "switch"):
            continue
        # brace-count from the opening brace at the match end
        i = m.end() - 1
        depth = 0
        j = i
        while j < len(src):
            c = src[j]
            if c == "{":
                depth += 1
            elif c == "}":
                depth -= 1
                if depth == 0:
                    break
            j += 1
        funcs[name] = src[m.start():j + 1]
    return funcs


def main():
    src_path, out_path = sys.argv[1], sys.argv[2]
    src = open(src_path).read()
    funcs = find_functions(src)
    missing = [n for n in WANTED if n not in funcs]
    if missing:
        print(f"extract: WANTED functions not found in {src_path}: "
              f"{missing}", file=sys.stderr)
        return 1
    chosen = {}
    queue = list(WANTED)
    while queue:
        name = queue.pop()
        if name in chosen or name not in funcs:
            continue
        body = funcs[name]
        chosen[name] = body
        for callee in re.findall(r"\b([A-Z][A-Za-z0-9_]*)\s*\(", body):
            if callee in funcs and callee not in chosen:
                queue.append(callee)
    # file-scope const/constexpr variables referenced by the bodies
    joined = "\n".join(chosen.values())
    vars_out = []
    for m in VAR_DEF.finditer(src):
        name = m.group(1)
        if name in chosen:
            continue
        if re.search(r"\b" + re.escape(name) + r"\b", joined):
            # take the full statement (to the terminating ';' at
            # brace depth 0, array initialisers included)
            j = m.end()
            depth = 0
            while j < len(src):
                c = src[j]
                if c == "{":
                    depth += 1
                elif c == "}":
                    depth -= 1
                elif c == ";" and depth == 0:
                    break
                j += 1
            vars_out.append(src[m.start():j + 1])
    # Emit in dependency order (callees before callers): the
    # extracted bodies call each other without forward declarations.
    ordered = []
    done = set()

    def emit(name):
        if name in done or name not in chosen:
            return
        done.add(name)
        for callee in re.findall(r"\b([A-Z][A-Za-z0-9_]*)\s*\(",
                                 chosen[name]):
            if callee != name:
                emit(callee)
        ordered.append(name)

    for name in WANTED:
        emit(name)
    with open(out_path, "w") as fh:
        fh.write("// generated by extract.py from src/dls_mem.cpp — "
                 "do not edit\n")
        for v in vars_out:
            fh.write(v + "\n")
        for name in ordered:
            fh.write(chosen[name] + "\n")
    print(f"extract: {len(chosen)} functions, {len(vars_out)} "
          f"file-scope constants from {src_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
