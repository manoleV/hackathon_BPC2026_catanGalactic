import sys
from collections import defaultdict

def debug(*args):
    print(*args, file=sys.stderr, flush=True)

def send(line):
    print(line, flush=True)

def readline():
    return sys.stdin.readline().strip()

SE_PROB = {}
for _d1 in range(1, 7):
    for _d2 in range(1, 7):
        _s = _d1 + _d2
        SE_PROB[_s] = SE_PROB.get(_s, 0) + 1/36

def solve():
    B = int(readline())

    for bp_idx in range(B):
        Z = int(readline())

        hexes = []
        for _ in range(19):
            parts = list(map(int, readline().split()))
            hexes.append((parts[0], parts[1], parts[2:8]))

        valid_edges = set()
        vertex_to_factories = defaultdict(list)
        vertex_adj = defaultdict(set)

        for comp, se, verts in hexes:
            n = len(verts)
            for i in range(n):
                u = verts[i]
                v = verts[(i+1) % n]
                edge = frozenset([u, v])
                valid_edges.add(edge)
                if comp != 5 and se != 0:
                    if (comp, se) not in vertex_to_factories[u]:
                        vertex_to_factories[u].append((comp, se))
                    if (comp, se) not in vertex_to_factories[v]:
                        vertex_to_factories[v].append((comp, se))

        for edge in valid_edges:
            u, v = tuple(edge)
            vertex_adj[u].add(v)
            vertex_adj[v].add(u)

        converter_at = defaultdict(list)
        for _ in range(6):
            parts = readline().split()
            cx = parts[0]
            count = int(parts[1])
            locs = list(map(int, parts[2:2+count]))
            for loc in locs:
                converter_at[loc].append(cx)

        def converter_bonus(v):
            if not converter_at[v]:
                return 0.0
            for cx in converter_at[v]:
                if cx != 'C31':
                    return 0.15
            return 0.05

        def vertex_value(v):
            freq = sum(SE_PROB.get(se, 0) for _, se in vertex_to_factories[v])
            return freq + converter_bonus(v)

        # Pick best pair of non-adjacent initial DCs
        all_v = list(range(54))
        scored = sorted(all_v, key=lambda v: -vertex_value(v))
        dc1, dc2 = -1, -1
        for i in range(len(scored)):
            v1 = scored[i]
            for j in range(i+1, len(scored)):
                v2 = scored[j]
                if v2 not in vertex_adj[v1]:
                    dc1, dc2 = v1, v2
                    break
            if dc1 != -1:
                break

        # Pick initial cables toward highest-value neighbors
        def best_neighbor(dc, used):
            best_v, best_s = -1, -1.0
            for nb in vertex_adj[dc]:
                if nb not in used:
                    s = vertex_value(nb)
                    if s > best_s:
                        best_s, best_v = s, nb
            if best_v == -1:
                for nb in vertex_adj[dc]:
                    return nb
            return best_v

        used = set()
        c1v = best_neighbor(dc1, used)
        used.add(c1v)
        c2v = best_neighbor(dc2, used)

        send(f"BUILD_DC {dc1}")
        send(f"BUILD_DC {dc2}")
        send(f"BUILD_CABLE {dc1} {c1v}")
        send(f"BUILD_CABLE {dc2} {c2v}")

        debug(f"BP{bp_idx} Z={Z}: dc1={dc1}({vertex_value(dc1):.3f}) dc2={dc2}({vertex_value(dc2):.3f})")

        dc_levels = {dc1: 1, dc2: 1}
        built_cables = {frozenset([dc1, c1v]), frozenset([dc2, c2v])}
        network = {dc1, dc2, c1v, c2v}

        def get_conv_ratio(give):
            cx = f"C{give}"
            for v in dc_levels:
                if cx in converter_at.get(v, []):
                    return 2
            for v in dc_levels:
                if 'C31' in converter_at.get(v, []):
                    return 3
            return 4

        def try_get(t, res, cmds):
            """Convert to get 1 unit of type t. Prefer surplus types."""
            order = sorted(range(5), key=lambda x: -res[x])
            for give in order:
                if give == t:
                    continue
                ratio = get_conv_ratio(give)
                if res[give] >= ratio:
                    cmds.append(f"CONVERT {give} {t}")
                    res = list(res)
                    res[give] -= ratio
                    res[t] += 1
                    return cmds, res, True
            return cmds, res, False

        def can_build_dc(v, res):
            if res[0]<1 or res[1]<1 or res[2]<1 or res[3]<1:
                return False
            if v in dc_levels:
                return False
            if any(nb in dc_levels for nb in vertex_adj[v]):
                return False
            return v in network

        def can_build_cable(u, v, res):
            if res[0]<1 or res[1]<1:
                return False
            edge = frozenset([u, v])
            if edge not in valid_edges or edge in built_cables:
                return False
            return u in network or v in network

        def can_upgrade(v, res):
            if v not in dc_levels:
                return False
            L = dc_levels[v]
            return res[3] >= L+1 and res[4] >= L+2

        for day in range(Z):
            SE_today = int(readline())
            res = list(map(int, readline().split()))

            commands = []

            # --- STEP 1: Try to build a new DC ---
            dc_candidates = sorted(
                [(vertex_value(v), v) for v in network
                 if v not in dc_levels
                 and all(nb not in dc_levels for nb in vertex_adj[v])],
                reverse=True
            )

            if dc_candidates:
                best_v = dc_candidates[0][1]
                # Try to get missing resources via conversion
                for t in range(4):
                    if res[t] < 1:
                        commands, res, _ = try_get(t, res, commands)
                if can_build_dc(best_v, res):
                    commands.append(f"BUILD_DC {best_v}")
                    dc_levels[best_v] = 1
                    network.add(best_v)
                    res[0]-=1; res[1]-=1; res[2]-=1; res[3]-=1

            # --- STEP 2: Build a cable if we have natural E+W ---
            cable_opts = sorted(
                [(vertex_value(nb), v, nb)
                 for v in network
                 for nb in vertex_adj[v]
                 if frozenset([v, nb]) in valid_edges
                 and frozenset([v, nb]) not in built_cables],
                reverse=True
            )

            if cable_opts:
                sc, cu, cv_c = cable_opts[0]
                if sc > 0.05 and can_build_cable(cu, cv_c, res):
                    # Have natural E+W, build cable directly
                    commands.append(f"BUILD_CABLE {cu} {cv_c}")
                    built_cables.add(frozenset([cu, cv_c]))
                    if cu in network: network.add(cv_c)
                    if cv_c in network: network.add(cu)
                    res[0]-=1; res[1]-=1
                elif sc > 0.05:
                    # Need to convert, but only if big surplus AND we'd actually get both E and W
                    max_surplus = max(res)
                    e_needed = max(0, 1 - res[0])
                    w_needed = max(0, 1 - res[1])
                    conversions_needed = e_needed + w_needed
                    # Each conversion costs at least 2 of something
                    # Only do it if we have >= 4*conversions_needed surplus elsewhere
                    surplus_others = sum(res[i] for i in range(5) if i not in (0, 1))
                    if surplus_others >= 2 * conversions_needed + 4:
                        res_copy = list(res)
                        cmds_copy = list(commands)
                        ok = True
                        if res_copy[0] < 1:
                            cmds_copy, res_copy, ok2 = try_get(0, res_copy, cmds_copy)
                            if not ok2:
                                ok = False
                        if ok and res_copy[1] < 1:
                            cmds_copy, res_copy, ok2 = try_get(1, res_copy, cmds_copy)
                            if not ok2:
                                ok = False
                        if ok and can_build_cable(cu, cv_c, res_copy):
                            commands = cmds_copy
                            res = res_copy
                            commands.append(f"BUILD_CABLE {cu} {cv_c}")
                            built_cables.add(frozenset([cu, cv_c]))
                            if cu in network: network.add(cv_c)
                            if cv_c in network: network.add(cu)
                            res[0]-=1; res[1]-=1

            # --- STEP 3: Upgrade best DC ---
            for v in sorted(dc_levels.keys(), key=lambda v: (-vertex_value(v), v)):
                if can_upgrade(v, res):
                    L = dc_levels[v]
                    commands.append(f"UPGRADE_DC {v}")
                    res[3] -= L+1
                    res[4] -= L+2
                    dc_levels[v] = L+1
                    break

            send(str(len(commands)))
            for cmd in commands:
                send(cmd)

    score_line = readline()
    debug(f"Final: {score_line}")

solve()