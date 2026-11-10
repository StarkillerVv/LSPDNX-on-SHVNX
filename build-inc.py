#!/usr/bin/env python3
# Phase 3 prototype driver: incremental compile + link for lspdnx.nro.
# FLAGS, UNITS, link args are byte-identical copies of build.sh's.
# Staleness: compiler-generated .d files (-MD -MP; -MD, not -MMD, so
# toolchain/system headers are recorded too and their changes are
# dep-driven) + a recipe key covering tool identities (resolved path
# + content hash for the compiler driver, its cc1plus/collect2/as/ld
# subtools, and elf2nro), compiler --version output, FLAGS, the UNITS
# list, link args and the linker script's content. Any recipe-key
# change invalidates ALL objects (flags/toolchain/unit-list/converter
# changes can never go silently stale).
# Fix-run (2026-10-26, StarkillerVv review): (A) .needs-stamp is
# created BEFORE link/conversion and removed by build-inc.sh only
# after the stamp/validate block succeeds; a zero ModuleId in an
# existing NRO also (re)creates it, so an interrupted post-build can
# never be silently accepted. (B) a prerequisite recorded in a .d
# file that no longer exists marks the TU stale - never filtered
# out - so a deleted header forces a recompile that fails loudly
# if the header is still required.
# Fix-run 2 (2026-10-26, re-review of v2):
# (D) the source-only dependency fallback now applies ONLY to
# assembly units (.s), which legitimately have no .d. A C++ unit
# whose .d is missing or malformed (unparseable / no rule for its
# object) is FORCED stale and recompiled. (v2 applied the fallback
# to every unit, so a deleted C++ .d silently degraded staleness
# to source-only and a stale object could be reused.)
# (E) dual-hash provenance: .nro-state records, at conversion time,
# the SHA-256 of the ELF that was converted AND of the NRO the
# conversion produced. Before the stamp block may run, the current
# ELF must still hash to the recorded ELF hash and the on-disk NRO
# to the recorded produced-NRO hash. The record is written ONLY
# after a conversion completes successfully, is verified on every
# run before any stamping, and is sealed (stage=stamped, stamped
# NRO hash) by build-inc.sh ONLY after stamp+validate succeed.
# Any mismatch - ELF rebuilt since, NRO replaced/truncated/swapped
# since, provenance missing/corrupt - forces a relink/reconversion
# from the current ELF; if that cannot run, the build fails loudly.
# Stamping can therefore never validate an NRO whose bytes are not
# the recorded conversion output of the current ELF.
# (Hardening) required subtools fail CLOSED: if cc1plus, collect2,
# as or ld cannot be resolved and hashed, the driver aborts before
# building rather than keying on a partial toolchain identity.
# Fix-run 3 (2026-10-26, v3 review - FINAL): a stale unit's
# previous object AND depfile are removed BEFORE compilation, and
# if the compile fails (any nonzero exit, including a signal),
# any partial object/depfile that invocation produced is removed
# before the driver aborts. A failed compile therefore leaves NO
# cache entry for that unit - never the previous good-looking
# pair, never a partial pair - and the abort happens inside the
# compile loop, before any link, conversion or stamping. (v1-v3
# compiled in place: a failed invocation could leave an old or
# partial object behind, and only the depfile checks stood
# between it and reuse.)
import glob, hashlib, json, os, subprocess, sys

ROOT = os.environ["ROOT"]
SHVNX = os.environ["SHVNX"]
CXX = os.environ["CXX"]
ELF2NRO = os.environ["ELF2NRO"]
OUT = os.environ["OUT"]
OBJDIR = os.path.join(OUT, "obj")
LD = os.path.join(SHVNX, "sdk", "plugin_link.ld")
STATE = os.path.join(OUT, ".nro-state")
MARKER = os.path.join(OUT, ".needs-stamp")

FLAGS = ["-march=armv8-a+crc", "-mtune=cortex-a57", "-mtp=soft",
         "-fPIC", "-O2", "-g", "-ffreestanding", "-fno-builtin",
         "-fno-stack-protector", "-fno-exceptions", "-fno-rtti",
         "-fno-threadsafe-statics", "-fvisibility=hidden",
         "-mno-outline-atomics", "-std=c++17", "-Wall", "-Wextra",
         "-Werror", "-I" + SHVNX + "/include"]

UNITS = [SHVNX + "/sdk/plugin_api.cpp", SHVNX + "/sdk/plugin_start.s",
         ROOT + "/src/svc.s", ROOT + "/src/core.cpp",
         ROOT + "/src/selftest.cpp", ROOT + "/src/doorlock.cpp",
         ROOT + "/src/tools.cpp", ROOT + "/src/records_computelink.cpp",
         ROOT + "/src/traffic_manager.cpp", ROOT + "/src/custody.cpp",
         ROOT + "/src/callouts.cpp", ROOT + "/src/backup_pursuit.cpp",
         ROOT + "/src/dls.cpp", ROOT + "/src/dls_mem.cpp",
         ROOT + "/src/duty.cpp", ROOT + "/src/pullover.cpp",
         ROOT + "/src/ped_menus.cpp", ROOT + "/src/menu.cpp",
         ROOT + "/src/btnicons.cpp", ROOT + "/src/megaphone.cpp"]

LINK_ARGS = ["-nostdlib", "-nostartfiles", "-shared",
             "-Wl,-T," + LD, "-Wl,-Bsymbolic,-z,defs,--hash-style=both"]


def run(cmd):
    r = subprocess.run(cmd, cwd=ROOT)
    if r.returncode != 0:
        sys.exit(f"FAILED ({r.returncode}): {' '.join(cmd)}")


def compile_unit(unit, obj, dep):
    # Fix-run 3: delete-before-compile + cleanup-on-failure (see
    # header). The pre-compile removal means a compile that fails
    # instantly cannot leave the previous object+depfile pair in
    # place; the on-failure removal means a compile that dies
    # mid-write cannot leave a partial pair. Either way the next
    # run sees the unit as missing-object stale and recompiles it
    # from scratch - there is no state in which a failed compile's
    # outputs are reusable.
    for f in (obj, dep):
        if os.path.isfile(f):
            os.remove(f)
    r = subprocess.run([CXX] + FLAGS + DEPFLAGS + ["-MF", dep,
                        "-c", unit, "-o", obj], cwd=ROOT)
    if r.returncode != 0:
        for f in (obj, dep):
            if os.path.isfile(f):
                os.remove(f)
        sys.exit(f"FAILED ({r.returncode}): compile of {unit}; "
                 "partial outputs removed - no cache entry "
                 "remains for this unit")


DEPFLAGS = ["-MD", "-MP"]
REQUIRED_SUBTOOLS = ("cc1plus", "collect2", "as", "ld")


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def _file_id(h, label, path):
    # Resolved path + size + content hash: a replaced or renamed tool
    # changes the key even when its --version string does not.
    h.update(label.encode())
    h.update(os.path.realpath(path).encode())
    data = open(path, "rb").read()
    h.update(str(len(data)).encode())
    h.update(hashlib.sha256(data).digest())


def _prog_name(name):
    # Resolve a compiler subtool the way the driver reports it. If
    # the driver returns a bare name, search only toolchain-derived
    # locations (never the host PATH). Returns None when unresolved;
    # the caller fails closed on None for required subtools.
    r = subprocess.run([CXX, "-print-prog-name=" + name],
                       capture_output=True, text=True)
    p = r.stdout.strip()
    if p and os.path.isfile(p):
        return os.path.realpath(p)
    if p and os.path.basename(p) == p:
        bindir = os.path.dirname(os.path.realpath(CXX))
        roots = [bindir,
                 os.path.join(bindir, "..", "aarch64-none-elf", "bin"),
                 os.path.join(bindir, "..", "libexec", "gcc")]
        cand = [os.path.join(bindir, "aarch64-none-elf-" + p)]
        for root in roots:
            cand.append(os.path.join(root, p))
            cand += glob.glob(os.path.join(root, "*", p))
            cand += glob.glob(os.path.join(root, "*", "*", p))
        for c in cand:
            if os.path.isfile(c):
                return os.path.realpath(c)
    return None


def recipe_key():
    # Fail closed: every required tool must resolve to a real file
    # and be hashed into the key. A partial toolchain identity is
    # never silently accepted (fix-run 2 hardening).
    tools = {"cxx": CXX, "elf2nro": ELF2NRO}
    for sub in REQUIRED_SUBTOOLS:
        p = _prog_name(sub)
        if p is None:
            sys.exit(f"recipe: REQUIRED subtool '{sub}' could not be "
                     f"resolved via {CXX} -print-prog-name={sub} - "
                     "refusing to build on a partial recipe key")
        tools["sub:" + sub] = p
    for label, path in tools.items():
        if not os.path.isfile(path):
            sys.exit(f"recipe: required tool '{label}' not a file: "
                     f"{path} - refusing to build")
    h = hashlib.sha256()
    ver = subprocess.run([CXX, "--version"], capture_output=True,
                         text=True).stdout
    h.update(ver.encode())
    for label in ("cxx", "sub:cc1plus", "sub:collect2", "sub:as",
                  "sub:ld", "elf2nro"):
        _file_id(h, label, tools[label])
    h.update("\0".join(FLAGS).encode())
    h.update("\0".join(DEPFLAGS).encode())
    h.update("\0".join(UNITS).encode())
    h.update("\0".join(LINK_ARGS).encode())
    h.update(open(LD, "rb").read())
    return h.hexdigest(), tools


def parse_depfile(dep, obj, unit):
    # Parse a -MD -MP depfile and return the prerequisite list of
    # the rule whose target is obj - or None when the depfile is
    # missing or malformed (unreadable, no rule for obj, or the
    # unit's own source absent from its prerequisites). Finding B
    # semantics preserved: prerequisites are NOT filtered by
    # existence - a recorded prerequisite that has been deleted
    # marks the TU stale (handled by the caller), never vanishes.
    try:
        text = open(dep).read()
    except OSError:
        return None
    rules = {}
    for line in text.replace("\\\n", " ").split("\n"):
        if ":" not in line:
            continue
        tgt, _, prereqs = line.partition(":")
        tgt = tgt.strip()
        if tgt:
            rules.setdefault(tgt, []).extend(prereqs.split())
    deps = rules.get(obj)
    if deps is None or unit not in deps:
        return None
    return deps


def write_state(stage, elf_hash, nro_hash):
    tmp = STATE + ".tmp"
    with open(tmp, "w") as fh:
        fh.write(json.dumps({"stage": stage, "elf_sha256": elf_hash,
                             "nro_sha256": nro_hash}) + "\n")
    os.replace(tmp, STATE)


def read_state():
    try:
        st = json.loads(open(STATE).read())
        if st["stage"] in ("converted", "stamped") \
                and len(st["elf_sha256"]) == 64 \
                and len(st["nro_sha256"]) == 64:
            return st
    except (OSError, ValueError, KeyError, TypeError):
        pass
    return None


def main():
    key, tools = recipe_key()
    print("tools: " + " | ".join(
        f"{k}={v}" for k, v in tools.items()))
    print(f"recipe: {key[:16]}")
    keyfile = os.path.join(OUT, "recipe.key")
    recipe_changed = True
    if os.path.isfile(keyfile):
        recipe_changed = open(keyfile).read().strip() != key
    if recipe_changed:
        for f in os.listdir(OBJDIR):
            os.remove(os.path.join(OBJDIR, f))
        open(keyfile, "w").write(key + "\n")
        print("recipe changed (compiler/flags/units/link inputs) -> "
              "all objects invalidated")

    objs, compiled = [], []
    for i, unit in enumerate(UNITS):
        obj = os.path.join(OBJDIR, f"{i}-{os.path.basename(unit)}.o")
        dep = obj + ".d"
        objs.append(obj)
        stale = recipe_changed or not os.path.isfile(obj)
        if not stale:
            omt = os.stat(obj).st_mtime_ns
            if unit.endswith(".s"):
                # The GCC driver emits no .d for assembly units
                # (verified: plugin_start.s / svc.s produce none,
                # and neither source includes anything) - their
                # only input is the source itself. Finding D: this
                # source-only fallback applies ONLY here.
                stale = os.stat(unit).st_mtime_ns > omt
            else:
                # C++ units REQUIRE a valid depfile (Finding D): a
                # missing or malformed .d forces recompilation -
                # header dependencies are never silently unchecked.
                deps = parse_depfile(dep, obj, unit)
                if deps is None:
                    stale = True
                else:
                    # Finding B: a recorded prerequisite that no
                    # longer exists marks the TU stale (the
                    # recompile then succeeds against the new
                    # source state or fails loudly on the missing
                    # include) - it is never silently dropped.
                    stale = any((not os.path.isfile(d))
                                or os.stat(d).st_mtime_ns > omt
                                for d in deps if d != obj)
        if stale:
            compile_unit(unit, obj, dep)
            compiled.append(os.path.basename(unit))

    elf = os.path.join(OUT, "plugin.elf")
    nro = os.path.join(OUT, "lspdnx.nro")
    stamp_marker = MARKER
    relink = recipe_changed or not os.path.isfile(elf) \
        or not os.path.isfile(nro)
    if not relink:
        emt = os.stat(elf).st_mtime_ns
        relink = os.stat(LD).st_mtime_ns > emt or \
            any(os.stat(o).st_mtime_ns > emt for o in objs)

    def convert(relink_first, why):
        # Finding A ordering: the marker is created BEFORE the
        # link/conversion that can produce a new NRO. Finding E
        # ordering: the provenance record is written ONLY after
        # the conversion completes successfully - if elf2nro fails,
        # run() aborts here, the previous record (if any) still
        # describes the previous conversion, and no path reaches
        # stamping with the stale artifact.
        open(stamp_marker, "w").write("1\n")
        if relink_first:
            run([CXX] + FLAGS + LINK_ARGS + objs + ["-o", elf])
        run([ELF2NRO, elf, nro])
        write_state("converted", sha256_file(elf), sha256_file(nro))
        print(f"provenance: converted ({why}); elf="
              f"{sha256_file(elf)[:12]} nro={sha256_file(nro)[:12]}")

    if relink:
        convert(True, "relink")
    else:
        st = read_state()
        if st is None:
            # Provenance missing/corrupt: the on-disk NRO cannot be
            # proven to derive from the current ELF - reconvert.
            if not os.path.isfile(elf):
                sys.exit("provenance: no state and no ELF - "
                         "cannot convert; refusing to stamp")
            convert(False, "provenance missing/corrupt")
        elif sha256_file(elf) != st["elf_sha256"]:
            # Input binding broken: the ELF changed since the
            # recorded conversion/stamping (e.g. a relink whose
            # conversion then failed - Finding E's window).
            convert(True, "ELF changed since recorded conversion")
        elif not os.path.isfile(nro) \
                or sha256_file(nro) != st["nro_sha256"]:
            # Output binding broken: the on-disk NRO is not the
            # recorded conversion output (tampered, truncated,
            # substituted, or deleted since conversion).
            convert(False, "NRO does not match recorded output")
        elif st["stage"] == "converted":
            # Dual-hash verification passed; the recorded output is
            # awaiting its stamp. (Re)create the marker so the
            # stamp block runs on exactly these verified bytes.
            open(stamp_marker, "w").write("1\n")
            print("provenance: verified (converted, awaiting stamp)")
        else:
            # stage == stamped and both hashes verify: a prior run
            # completed stamp+validate (the sealed record + hash
            # match is the proof). A leftover marker is stale state
            # from a kill between sealing and marker removal -
            # clear it; the stamp block must NOT re-stamp.
            if os.path.isfile(stamp_marker):
                os.remove(stamp_marker)
                print("provenance: verified (stamped); cleared "
                      "stale marker")
            else:
                print("provenance: verified (stamped)")

    print(f"compiled: {len(compiled)} unit(s)"
          + (": " + ", ".join(compiled) if compiled else "")
          + f"; relink: {'yes' if relink else 'no'}"
          + ("" if relink else "; lspdnx.nro up to date"))


if __name__ == "__main__":
    main()
