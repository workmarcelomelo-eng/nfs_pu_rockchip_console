"""FLAGABI table for tools/lift.py: which functions read flags at entry and which return flags to a caller that
reads them.  python tools/flagabi.py out/PORSCHE.EXE  (writes FLAGABI_OUT, default out/flagabi.json;   JTSWITCH / OVERRIDE / HOOKS as in gen.sh)
A fixed point over all functions: live_in[f] = flags live at f's entry; a function belongs to flags_out when flags
are live after some direct call to it, and so does what it tail-jumps to."""
import sys, os, json, multiprocessing as mp
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lift, genall
_L = None
def _init():
    global _L; _L = lift.Lifter(sys.argv[1], trap=True)
def _cfg(a):
    try:
        b, _ = _L.discover(a)
        g = lift.abi_cfg(b, _L.in_text, _L.jtab)
    except Exception: return a, None, ()
    tails = set()
    for ba in b:
        ins = b[ba]
        if not ins: continue
        i = ins[-1]
        if i.mnemonic.startswith('j') and i.operands and i.operands[0].type == lift.X86_OP_IMM and i.operands[0].imm not in b: tails.add(i.operands[0].imm)
        elif not i.mnemonic.startswith(('j', 'ret')) and i.address + i.size not in b: tails.add(i.address + i.size)
    return a, g, tails
if __name__ == '__main__':
    genall.EXE = sys.argv[1]
    funcs, fixed, rel = genall.discover_all()
    if os.environ.get('JTSWITCH', '') == '1': funcs, _ = genall.drop_table_targets(funcs, fixed, rel)
    with mp.Pool(min(16, os.cpu_count()), _init) as p: cfg = {a: (g, t) for a, g, t in p.imap_unordered(_cfg, funcs, chunksize=64)}
    bad = [a for a in cfg if cfg[a][0] is None]
    live = {a: 0 for a in cfg}; out = set(bad); ind = {}
    for a in bad: live[a] = lift.F_ALL
    callers = {}
    for a, (g, t) in cfg.items():
        for (_s, _e, kl) in (g or {}).values():
            for k in kl:
                if k[3] == 1: callers.setdefault(k[4], set()).add(a)
    work = set(a for a in cfg if cfg[a][0] is not None); rounds = 0
    while work:
        rounds += 1; nxt = set()
        for a in work:
            g, tails = cfg[a]
            li, _af, ca = lift.abi_liveness(g, a, live, a in out)
            if li | live[a] != live[a]: live[a] |= li; nxt |= {c for c in callers.get(a, ()) if cfg[c][0]}
            for at, (cur, kind, tgt) in ca.items():
                if not cur: continue
                if kind == 2: ind[at] = cur
                elif tgt not in out:
                    out.add(tgt)
                    if tgt in cfg and cfg[tgt][0]: nxt.add(tgt)
            if a in out:
                for t in tails:
                    if t not in out:
                        out.add(t)
                        if t in cfg and cfg[t][0]: nxt.add(t)
        work = nxt
    li = {hex(a): v for a, v in live.items() if v}
    json.dump({'live_in': li, 'flags_out': [hex(a) for a in sorted(out)]}, open(os.environ.get("FLAGABI_OUT", "out/flagabi.json"), 'w'))
    print(f"flagabi: {len(cfg)} functions, {rounds} rounds, {len(bad)} not analysed, {len(li)} read flags at entry, {len(out)} return flags, {len(ind)} indirect calls with flags live after: {[hex(a) for a in list(ind)[:8]]}")
    print("  entry:", list(li.items())[:12]); print("  out:", [hex(a) for a in sorted(out)][:30])
