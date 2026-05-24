#include <iostream>
#include <vector>
#include <string>
#include <map>
#include <set>
#include <algorithm>

using namespace std;

struct Hex {
    int component;
    int se;
    int nodes[6];
};

int main() {
    // Optimizare vitală pentru viteza I/O
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int B;
    if (!(cin >> B)) return 0;

    while (B--) {
        int Z;
        if (!(cin >> Z)) break;

        vector<Hex> hexes(19);
        vector<vector<pair<int, int>>> node_facs(54);

        for (int i = 0; i < 19; i++) {
            cin >> hexes[i].component >> hexes[i].se;
            for (int j = 0; j < 6; j++) {
                cin >> hexes[i].nodes[j];
                if (hexes[i].component != 5) {
                    node_facs[hexes[i].nodes[j]].push_back({hexes[i].component, hexes[i].se});
                }
            }
        }

        map<int, set<string>> node_converters;
        for (int i = 0; i < 6; i++) {
            string cx;
            int count;
            cin >> cx >> count;
            for (int j = 0; j < count; j++) {
                int node;
                cin >> node;
                node_converters[node].insert(cx);
            }
        }

        vector<set<int>> adj(54);
        for (int i = 0; i < 19; i++) {
            for (int j = 0; j < 6; j++) {
                int u = hexes[i].nodes[j];
                int v = hexes[i].nodes[(j + 1) % 6];
                adj[u].insert(v);
                adj[v].insert(u);
            }
        }

        // Calculează de câte ori pică zarul dintr-un total de 36 posibilități (matematica din Catan)
        auto probabilitate_zar = [](int se) -> int {
            if (se < 2 || se > 12) return 0;
            int ways[13] = {0, 0, 1, 2, 3, 4, 5, 6, 5, 4, 3, 2, 1};
            return ways[se];
        };

        // Scorul ia în calcul probabilitatea de a primi resurse!
        auto score = [&](int u) -> int {
            int s = 0;
            for (auto &f : node_facs[u]) {
                int prob = probabilitate_zar(f.second);
                if (f.first == 3 || f.first == 4) s += prob * 20; // RAM și GPU multiplicat cu probabilitatea
                else s += prob * 5; // Alte resurse (mai puțin importante, dar bune la schimb)
            }
            if (node_converters[u].count("C3")) s += 150; // Portul de RAM e cel mai valoros
            if (node_converters[u].count("C4")) s += 150; // Portul de GPU
            if (node_converters[u].count("C31")) s += 40; 
            return s;
        };

        // --- FAZA DE PLASARE INIȚIALĂ ---
        int dc1 = -1, best = -1;
        for (int i = 0; i < 54; i++) {
            int s = score(i);
            if (s > best) {
                best = s;
                dc1 = i;
            }
        }

        int dc2 = -1;
        best = -1;
        for (int i = 0; i < 54; i++) {
            if (i == dc1 || adj[dc1].count(i)) continue; // Regula distanței
            int s = score(i);
            if (s > best) {
                best = s;
                dc2 = i;
            }
        }

        if (dc1 == -1) dc1 = 0;
        if (dc2 == -1) {
            for (int i = 0; i < 54; i++) {
                if (i != dc1 && !adj[dc1].count(i)) { dc2 = i; break; }
            }
        }

        auto safe_neighbor = [&](int u) -> int {
            if (!adj[u].empty()) return *adj[u].begin();
            return (u + 1) % 54;
        };

        int cb1_v = safe_neighbor(dc1);
        int cb2_v = safe_neighbor(dc2);

        cout << "BUILD_DC " << dc1 << "\n";
        cout << "BUILD_DC " << dc2 << "\n";
        cout << "BUILD_CABLE " << dc1 << " " << cb1_v << "\n";
        cout << "BUILD_CABLE " << dc2 << " " << cb2_v << "\n";
        cout.flush();

        set<int> my_dcs = {dc1, dc2};
        map<int, int> dc_levels;
        dc_levels[dc1] = 1;
        dc_levels[dc2] = 1;

        set<pair<int, int>> my_cables = {
            {min(dc1, cb1_v), max(dc1, cb1_v)}, 
            {min(dc2, cb2_v), max(dc2, cb2_v)}
        };
        set<int> connected_nodes = {dc1, cb1_v, dc2, cb2_v};

        // --- BUCLA DE JOC ZILNICĂ ---
        for (int z = 1; z <= Z; ++z) {
            int current_se;
            long long comp[5];
            cin >> current_se;
            for (int i = 0; i < 5; ++i) cin >> comp[i];

            vector<string> daily_commands;

            // Funcție dinamică pentru a afla costul de conversie la momentul actual
            auto get_cost = [&](int res_id) -> int {
                bool has_spec = false, has_gen = false;
                string spec_c = "C" + to_string(res_id);
                for (int dc : my_dcs) {
                    if (node_converters[dc].count(spec_c)) has_spec = true;
                    if (node_converters[dc].count("C31")) has_gen = true;
                }
                if (has_spec) return 2;
                if (has_gen) return 3;
                return 4;
            };

            // 1. EFECTUL DE PÂLNIE (Ardem resursele slabe pentru RAM și GPU)
            for (int src = 0; src <= 2; ++src) { // 0=Energie, 1=Apă, 2=Date
                int cost = get_cost(src);
                // Păstrăm fix 1 bucată din fiecare pentru o eventuală expansiune viitoare
                while (comp[src] >= cost + 1) { 
                    int dest = (comp[3] <= comp[4]) ? 3 : 4; // Umplem ce ne lipsește mai mult
                    daily_commands.push_back("CONVERT " + to_string(src) + " " + to_string(dest));
                    comp[src] -= cost;
                    comp[dest] += 1;
                }
            }

            // Echilibrare RAM - GPU (Dacă avem dezechilibre uriașe, convertim între ele)
            int cost_ram = get_cost(3);
            while (comp[3] >= comp[4] + cost_ram + 2) {
                daily_commands.push_back("CONVERT 3 4");
                comp[3] -= cost_ram; comp[4]++;
            }
            int cost_gpu = get_cost(4);
            while (comp[4] >= comp[3] + cost_gpu + 2) {
                daily_commands.push_back("CONVERT 4 3");
                comp[4] -= cost_gpu; comp[3]++;
            }

            // 2. FAZA DE UPGRADE (Maximizarea Producției)
            bool upgraded_this_turn = true;
            while (upgraded_this_turn) {
                upgraded_this_turn = false;
                int best_upgrade_target = -1;
                int min_level = 1e9; // Căutăm cel mai ieftin upgrade (nivelul cel mai mic)

                for (int dc : my_dcs) {
                    int L = dc_levels[dc];
                    if (comp[3] >= L + 1 && comp[4] >= L + 2) {
                        // Vrem să dăm upgrade primului care e cel mai ieftin
                        if (L < min_level) {
                            min_level = L;
                            best_upgrade_target = dc;
                        }
                    }
                }

                if (best_upgrade_target != -1) {
                    daily_commands.push_back("UPGRADE_DC " + to_string(best_upgrade_target));
                    comp[3] -= (min_level + 1);
                    comp[4] -= (min_level + 2);
                    dc_levels[best_upgrade_target]++;
                    upgraded_this_turn = true; // Repetăm dacă ne mai permitem alt upgrade
                }
            }

            // 3. FAZA DE EXPANSIUNE (Doar dacă am terminat de upgadat și avem resturi)
            if (comp[0] >= 1 && comp[1] >= 1 && comp[2] >= 1 && comp[3] >= 1) {
                int target_dc = -1;
                int best_expansion_score = -1;

                for (int node : connected_nodes) {
                    if (my_dcs.count(node)) continue;
                    bool valid = true;
                    for (int v : adj[node]) {
                        if (my_dcs.count(v)) { valid = false; break; }
                    }

                    if (valid) {
                        int s = score(node);
                        // Extindem doar dacă nodul merită (are potențial de producție minim)
                        if (s > best_expansion_score && s > 20) { 
                            best_expansion_score = s;
                            target_dc = node;
                        }
                    }
                }

                if (target_dc != -1) {
                    daily_commands.push_back("BUILD_DC " + to_string(target_dc));
                    my_dcs.insert(target_dc);
                    dc_levels[target_dc] = 1;
                    comp[0]--; comp[1]--; comp[2]--; comp[3]--;
                }
            }

            // 4. PRELUNGIREA CABLURILOR (Dacă mai avem Energie și Apă)
            while (comp[0] >= 1 && comp[1] >= 1) {
                int u_next = -1, v_next = -1;
                int best_cable_score = -1;

                for (int u : connected_nodes) {
                    for (int v : adj[u]) {
                        pair<int, int> edge = {min(u, v), max(u, v)};
                        if (!my_cables.count(edge)) {
                            int s = score(v);
                            if (s > best_cable_score) {
                                best_cable_score = s;
                                u_next = u;
                                v_next = v;
                            }
                        }
                    }
                }

                if (u_next != -1 && best_cable_score > 0) { // Construim doar înspre zone bune
                    daily_commands.push_back("BUILD_CABLE " + to_string(u_next) + " " + to_string(v_next));
                    my_cables.insert({min(u_next, v_next), max(u_next, v_next)});
                    connected_nodes.insert(v_next);
                    comp[0]--; comp[1]--;
                } else {
                    break;
                }
            }

            // Trimitem tot batch-ul de comenzi din ziua respectivă
            cout << daily_commands.size() << "\n";
            for (const string& cmd : daily_commands) {
                cout << cmd << "\n";
            }
            cout.flush();
        }
    }

    return 0;
}