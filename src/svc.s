// LSPDNX DLS memory backend — raw Horizon SVC stubs.
// Copied verbatim from the Route B probe line (routeb-diff/src72/svc.s),
// where it was hardware-proven across runs 3-10. The query-memory stub is
// mechanically identical to ScriptHookV-NX's own host stub
// (source/core/start.s, sh_query_memory): svc 0x6 is svcQueryMemory. The
// host runs this exact instruction sequence in-process on this title;
// the plugin reuses it because a plugin gets no nn::os and no host
// symbol for it — the SVC is the only path to the process memory map.
.section .text.rb_query_memory,"ax",%progbits
.global rb_query_memory
.hidden rb_query_memory
rb_query_memory:
    str x1, [sp, #-16]!
    svc 0x6
    ldr x2, [sp], #16
    str w1, [x2]
    ret
