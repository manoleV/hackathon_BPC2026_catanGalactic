#include <bits/stdc++.h>
using namespace std;
typedef long long ll;

// ── constants ─────────────────────────────────────────────────────────────────
const int NUM_COMP  = 5;
const int FIXED_N   = 54;
const int FIXED_H   = 19;
const int NUM_CONV  = 6;   // always C0,C1,C2,C3,C4,C31

enum Comp { ENERGY=0, WATER=1, DATA=2, RAM=3, GPU=4 };

// ── structures ────────────────────────────────────────────────────────────────
struct Hex  { int comp, se, nd[6]; };
struct Conv { int type; vector<int> nodes; };

// ── game ─────────────────────────────────────────────────────────────────────
struct Game {
    int Z;
    Hex  hex[FIXED_H];
    Conv conv[NUM_CONV];

    // graph
    int M;
    vector<pair<int,int>> edges;
    map<pair<int,int>,int> edge_map;
    vector<int> nadj[FIXED_N];   // adjacent nodes
    vector<int> nedge[FIXED_N];  // incident edge indices
    vector<int> nhex[FIXED_N];   // non-trash hex indices touching node

    // converter lookup: nc[v][0-4]=C0-C4, nc[v][5]=C31
    bool nc[FIXED_N][6];

    // game state
    int  bld[FIXED_N];   // 0 = no DC, >0 = level
    vector<bool> cable;
    ll   res[NUM_COMP];
    
    // logic flags
    bool is_endgame = false;

    // ── parsing ───────────────────────────────────────────────────────────────
    void parse(istream& in) {
        in >> Z;
        for (int i = 0; i < FIXED_H; i++) {
            in >> hex[i].comp >> hex[i].se;
            for (int j = 0; j < 6; j++) in >> hex[i].nd[j];
        }
        
        // FIX DEADLOCK: Citim fix cele 6 convertoare pentru a nu consuma token-ul pentru Ziua 1
        for (int i = 0; i < NUM_CONV; i++) {
            string cx;
            int count;
            in >> cx >> count;
            conv[i].type = stoi(cx.substr(1));
            conv[i].nodes.resize(count);
            for (int j = 0; j < count; j++) {
                in >> conv[i].nodes[j];
            }
        }
    }

    // ── derive graph & lookup tables ──────────────────────────────────────────
    void derive() {
        edges.clear(); edge_map.clear();
        for (int v = 0; v < FIXED_N; v++) {
            nadj[v].clear(); nedge[v].clear(); nhex[v].clear();
        }
        memset(nc, 0, sizeof(nc));
        memset(bld, 0, sizeof(bld));

        for (int h = 0; h < FIXED_H; h++) {
            for (int j = 0; j < 6; j++) {
                int u = hex[h].nd[j], v = hex[h].nd[(j+1)%6];
                auto key = make_pair(min(u,v), max(u,v));
                if (!edge_map.count(key)) {
                    edge_map[key] = (int)edges.size();
                    edges.push_back(key);
                }
            }
            if (hex[h].comp != 5)   // non-trash
                for (int j = 0; j < 6; j++)
                    nhex[hex[h].nd[j]].push_back(h);
        }
        M = (int)edges.size();
        cable.assign(M, false);

        for (int i = 0; i < M; i++) {
            int u = edges[i].first;
            int v = edges[i].second;
            nadj[u].push_back(v); nedge[u].push_back(i);
            nadj[v].push_back(u); nedge[v].push_back(i);
        }

        for (int i = 0; i < NUM_CONV; i++) {
            int ci = (conv[i].type == 31) ? 5 : conv[i].type;
            for (int v : conv[i].nodes) nc[v][ci] = true;
        }
    }

    // ── helpers ───────────────────────────────────────────────────────────────

    int prob(int se) const {
        if (se < 2 || se > 12) return 0;
        static const int ways[] = {0, 0, 1, 2, 3, 4, 5, 6, 5, 4, 3, 2, 1};
        return ways[se];
    }

    int node_score(int v) const {
        int score = 0;
        set<int> seen_comp;
        for (int h : nhex[v]) {
            int p = prob(hex[h].se);
            if (hex[h].comp == RAM || hex[h].comp == GPU) score += p * 20;
            else score += p * 5;
            seen_comp.insert(hex[h].comp);
        }
        score += (int)seen_comp.size() * 10;
        if (nc[v][5]) score += 30;           
        if (nc[v][RAM]) score += 100;        
        if (nc[v][GPU]) score += 100;        
        return score;
    }

    bool cable_connected(int v) const {
        for (int e : nedge[v]) if (cable[e]) return true;
        return false;
    }

    bool dist_ok(int v) const {
        if (bld[v]) return false;
        for (int u : nadj[v]) if (bld[u]) return false;
        return true;
    }

    int conv_rate(int t) const {
        for (int v = 0; v < FIXED_N; v++)
            if (bld[v] && nc[v][t]) return 2;
        for (int v = 0; v < FIXED_N; v++)
            if (bld[v] && nc[v][5]) return 3;
        return 4;
    }

    void do_build_dc(int v, vector<string>& acts) {
        bld[v] = 1;
        res[ENERGY]--; res[WATER]--; res[DATA]--; res[RAM]--;
        acts.push_back("BUILD_DC " + to_string(v));
    }

    void do_build_cable(int ei, vector<string>& acts) {
        cable[ei] = true;
        res[ENERGY]--; res[WATER]--;
        int u = edges[ei].first;
        int v = edges[ei].second;
        acts.push_back("BUILD_CABLE " + to_string(u) + " " + to_string(v));
    }

    void do_convert(int give, int get, vector<string>& acts) {
        int rate = conv_rate(give);
        res[give] -= rate; res[get]++;
        acts.push_back("CONVERT " + to_string(give) + " " + to_string(get));
    }

    void do_upgrade(int v, vector<string>& acts) {
        int lvl = bld[v];
        int target = lvl + 1;
        res[RAM] -= target; res[GPU] -= (target + 1);
        bld[v] = target;
        acts.push_back("UPGRADE_DC " + to_string(v));
    }

    bool can_afford_upgrade(int v) const {
        int target = bld[v] + 1;
        return res[RAM] >= target && res[GPU] >= (target + 1);
    }

    bool convert_to_afford(const int target[NUM_COMP], vector<string>& acts) {
        for (int need = 0; need < NUM_COMP; need++) {
            while (res[need] < (ll)target[need]) {
                int best_give = -1;
                ll best_surplus = LLONG_MIN;
                for (int give = 0; give < NUM_COMP; give++) {
                    if (give == need) continue;
                    int rate = conv_rate(give);
                    if (res[give] - rate < (ll)target[give]) continue;
                    
                    // Protecție supremă pe parcursul jocului: interzicem topirea RAM/GPU!
                    if (!is_endgame && (give == RAM || give == GPU) && need != RAM && need != GPU) {
                        continue; 
                    }

                    ll surplus = res[give] - rate - (ll)target[give];
                    
                    if (surplus > best_surplus) {
                        best_surplus = surplus;
                        best_give = give;
                    }
                }
                if (best_give < 0) return false;
                do_convert(best_give, need, acts);
            }
        }
        return true;
    }

    bool node_produces(int v, int comp_type) const {
        for (int h : nhex[v]) if (hex[h].comp == comp_type) return true;
        return false;
    }

    int pair_score(int v1, int v2) const {
        bool has_e = node_produces(v1,ENERGY) || node_produces(v2,ENERGY);
        bool has_w = node_produces(v1,WATER)  || node_produces(v2,WATER);
        bool has_r = node_produces(v1,RAM) || node_produces(v2,RAM);
        int penalty = (has_e ? 0 : 30) + (has_w ? 0 : 30) + (has_r ? 0 : 20);
        return node_score(v1) + node_score(v2) - penalty;
    }

    // ── initial placement ─────────────────────────────────────────────────────
    void initial_placement(ostream& out) {
        vector<int> order(FIXED_N);
        iota(order.begin(), order.end(), 0);
        sort(order.begin(), order.end(), [&](int a, int b){
            return node_score(a) > node_score(b);
        });

        int top = min(25, FIXED_N);
        int best_ps = -1, v1 = order[0], v2 = -1;
        for (int i = 0; i < top; i++) {
            int a = order[i];
            set<int> adj_a(nadj[a].begin(), nadj[a].end());
            for (int j = i+1; j < top; j++) {
                int b = order[j];
                if (adj_a.count(b)) continue;
                int ps = pair_score(a, b);
                if (ps > best_ps) { best_ps = ps; v1 = a; v2 = b; }
            }
        }
        if (v2 < 0) {
            set<int> adj1(nadj[v1].begin(), nadj[v1].end());
            for (int v : order) {
                if (v == v1 || adj1.count(v)) continue;
                v2 = v; break;
            }
        }

        bld[v1] = bld[v2] = 1;
        out << "BUILD_DC " << v1 << "\n";
        out << "BUILD_DC " << v2 << "\n";

        auto best_cable_from = [&](int dc, int exclude_edge) {
            int best_e = -1, best_val = -1;
            for (int i = 0; i < (int)nadj[dc].size(); i++) {
                int e = nedge[dc][i];
                if (e == exclude_edge) continue;
                int u = nadj[dc][i];
                int val = node_score(u);
                for (int w : nadj[u]) {
                    if (w != dc) val = max(val, node_score(u) + node_score(w) / 2);
                }
                if (val > best_val) { best_val = val; best_e = e; }
            }
            return best_e;
        };
        int e1 = best_cable_from(v1, -1);
        int e2 = best_cable_from(v2, e1);
        cable[e1] = cable[e2] = true;
        out << "BUILD_CABLE " << edges[e1].first  << " " << edges[e1].second << "\n";
        out << "BUILD_CABLE " << edges[e2].first  << " " << edges[e2].second << "\n";
        out.flush();
    }

    bool in_network(int v) const {
        return bld[v] || cable_connected(v);
    }

    int find_best_cable_to_build() {
        vector<int> dist(FIXED_N, INT_MAX);
        vector<int> par(FIXED_N, -1);
        vector<int> par_edge(FIXED_N, -1);
        deque<int> q;

        for (int v = 0; v < FIXED_N; v++) {
            if (in_network(v)) { dist[v] = 0; q.push_back(v); }
        }
        while (!q.empty()) {
            int u = q.front(); q.pop_front();
            for (int i = 0; i < (int)nadj[u].size(); i++) {
                int v = nadj[u][i];
                int e = nedge[u][i];
                int w = cable[e] ? 0 : 1;
                if (dist[u] + w < dist[v]) {
                    dist[v] = dist[u] + w;
                    par[v] = u; par_edge[v] = e;
                    if (w == 0) q.push_front(v);
                    else        q.push_back(v);
                }
            }
        }

        int best_edge = -1;
        float best_val = -1.f;
        for (int v = 0; v < FIXED_N; v++) {
            if (dist[v] == 0 || dist[v] == INT_MAX) continue;
            if (dist[v] > 3) continue;
            if (!dist_ok(v)) continue;
            
            if (!is_endgame && node_score(v) < 15) continue; 
            
            float val = 0;
            if (is_endgame) val = 100.0f / dist[v]; 
            else val = (float)node_score(v) / (dist[v] * dist[v]); 

            if (val > best_val) {
                best_val = val;
                int cur = v;
                while (dist[par[cur]] > 0) cur = par[cur];
                best_edge = par_edge[cur];
            }
        }
        return best_edge;
    }

    // ── per-day strategy ──────────────────────────────────────────────────────
    void play_day(ostream& out) {
        vector<string> acts;
        static const int cost_dc[]    = {1,1,1,1,0};
        static const int cost_cable[] = {1,1,0,0,0};

        bool progress = true;
        while (progress) {
            progress = false;

            // 1. BUILD_DC 
            {
                int best = -1, best_sc = -1;
                for (int v = 0; v < FIXED_N; v++) {
                    if (cable_connected(v) && dist_ok(v)) {
                        int sc = node_score(v);
                        if (sc > best_sc) { best_sc = sc; best = v; }
                    }
                }
                if (best >= 0) {
                    ll snap[NUM_COMP]; for(int i=0;i<NUM_COMP;i++) snap[i]=res[i];
                    vector<string> conv_acts;
                    if (convert_to_afford(cost_dc, conv_acts)) {
                        for (auto& a : conv_acts) acts.push_back(a);
                        do_build_dc(best, acts);
                        progress = true; continue;
                    }
                    for(int i=0;i<NUM_COMP;i++) res[i]=snap[i];
                }
            }

            bool has_good_dc_spot = false;
            for (int v = 0; v < FIXED_N; v++) {
                if (cable_connected(v) && dist_ok(v) && (is_endgame || node_score(v) >= 15)) {
                    has_good_dc_spot = true; break;
                }
            }

            // 2. BUILD_CABLE
            if (!has_good_dc_spot || is_endgame) {
                int e = find_best_cable_to_build();
                if (e >= 0 && !cable[e]) {
                    ll snap[NUM_COMP]; for(int i=0;i<NUM_COMP;i++) snap[i]=res[i];
                    vector<string> conv_acts;
                    if (convert_to_afford(cost_cable, conv_acts)) {
                        for (auto& a : conv_acts) acts.push_back(a);
                        do_build_cable(e, acts);
                        progress = true; continue;
                    }
                    for(int i=0;i<NUM_COMP;i++) res[i]=snap[i];
                }
            }

            // 3. UPGRADE_DC
            if (!is_endgame) {
                int best_v = -1, best_lvl = INT_MAX;
                for (int v = 0; v < FIXED_N; v++) {
                    if (bld[v] && bld[v] < best_lvl) { best_lvl = bld[v]; best_v = v; }
                    else if (bld[v] && bld[v] == best_lvl && node_score(v) > node_score(best_v)) {
                        best_v = v;
                    }
                }
                if (best_v >= 0) {
                    if (can_afford_upgrade(best_v)) {
                        do_upgrade(best_v, acts); progress = true;
                    } else if (!has_good_dc_spot) {
                        int cost_upg[NUM_COMP] = {0, 0, 0, best_lvl+1, best_lvl+2};
                        ll snap[NUM_COMP]; for(int i=0;i<NUM_COMP;i++) snap[i]=res[i];
                        vector<string> conv_acts;
                        if (convert_to_afford(cost_upg, conv_acts)) {
                            for (auto& a : conv_acts) acts.push_back(a);
                            do_upgrade(best_v, acts);
                            progress = true;
                        } else {
                            for(int i=0;i<NUM_COMP;i++) res[i]=snap[i];
                        }
                    }
                }
            }
        }

        out << acts.size() << "\n";
        for (auto& a : acts) out << a << "\n";
        out.flush();
    }

    // ── main loop ─────────────────────────────────────────────────────────────
    void solve(istream& in, ostream& out) {
        parse(in);
        derive();
        initial_placement(out);

        for (int z = 1; z <= Z; z++) {
            is_endgame = (Z - z <= 15);
            int se; in >> se;
            for (int i = 0; i < NUM_COMP; i++) in >> res[i];
            play_day(out);
        }
    }
};

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);
    int G; cin >> G;
    for (int g = 0; g < G; g++) {
        if (!cin) break;
        Game game;
        game.solve(cin, cout);
    }
}
