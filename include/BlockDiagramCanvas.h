#pragma once
#include "FormulaCheatSheetTab.h"
#include <queue>
#include <set>

// =============================================================================
// Engine 6 & Tab 7: Interactive Block Diagram Studio (Bareiss / Graph Reducer)
// =============================================================================
struct DiagramNode {
    std::string id;
    std::string kind; // "INPUT", "SUM", "BLOCK", "BRANCH", "OUTPUT"
    std::string label;
    double x = 100.0, y = 200.0;
    std::string num_str = "1";
    std::string den_str = "1";
};

struct DiagramEdge {
    std::string id;
    std::string src_id;
    std::string dst_id;
    int sign = 1; // +1 or -1
};

struct DiagramSolution {
    std::vector<Complex> poles_T, zeros_T;
    double gain_T = 1.0;
    std::string latex_T;
    std::vector<Complex> poles_G, zeros_G;
    double gain_G = 1.0;
    std::string latex_G;
    bool has_feedback_loop = false;
    std::string warning_msg;
};

class BlockDiagramAlgebraEngine {
public:
    static double polyMaxNorm(const Poly& p) {
        double m = 0.0;
        for (const auto& c : p) m = std::max(m, std::abs(c));
        return m;
    }

    static bool isPolyZero(const Poly& p, double abs_tol = 1e-13) {
        return polyMaxNorm(p) <= abs_tol;
    }

    static Poly polyTrimRel(const Poly& p, double rel_tol = 1e-12) {
        if (p.empty()) return {Complex(0.0, 0.0)};
        double m = polyMaxNorm(p);
        if (m <= 1e-14) return {Complex(0.0, 0.0)};
        double cutoff = m * rel_tol;
        size_t idx = 0;
        while (idx + 1 < p.size() && std::abs(p[idx]) <= cutoff) ++idx;
        Poly out(p.begin() + idx, p.end());
        for (auto& c : out) {
            if (std::abs(c.real()) <= cutoff) c.real(0.0);
            if (std::abs(c.imag()) <= cutoff) c.imag(0.0);
        }
        return out;
    }

    // Exact polynomial division for Bareiss elimination (algebraically zero remainder)
    static Poly exactPolyDiv(const Poly& u_in, const Poly& v_in) {
        Poly u = polyTrimRel(u_in);
        Poly v = polyTrimRel(v_in);
        if (isPolyZero(u)) return {Complex(0.0, 0.0)};
        if (isPolyZero(v)) throw std::runtime_error("Zero pivot encountered during diagram reduction.");
        if (v.size() == 1) return polyTrimRel(polyScale(u, Complex(1.0, 0.0) / v[0]));
        if (u.size() < v.size()) return {Complex(0.0, 0.0)};

        size_t deg_q = u.size() - v.size();
        Poly q(deg_q + 1, Complex(0.0, 0.0));
        Poly rem = u;
        for (size_t k = 0; k <= deg_q; ++k) {
            Complex factor = rem[k] / v[0];
            q[k] = factor;
            for (size_t j = 0; j < v.size(); ++j) {
                rem[k + j] -= factor * v[j];
            }
        }
        return polyTrimRel(q);
    }

    static std::tuple<std::vector<Complex>, std::vector<Complex>, double> reduceRational(
        const Poly& num_in, const Poly& den_in, double cancel_tol = 1e-3)
    {
        Poly nt = polyTrimRel(num_in, 1e-11);
        Poly dt = polyTrimRel(den_in, 1e-11);
        if (isPolyZero(dt, 1e-12)) {
            throw std::runtime_error("Algebraic loop / singular denominator (1 - LoopGain = 0)");
        }
        if (isPolyZero(nt, 1e-12)) return {{}, {}, 0.0};

        double gain = nt[0].real() / dt[0].real();
        auto z_raw = solvePolynomialRoots(nt);
        auto p_raw = solvePolynomialRoots(dt);

        // Cancel matching pole-zero pairs
        std::vector<bool> p_used(p_raw.size(), false);
        std::vector<Complex> z_keep;
        for (const auto& z : z_raw) {
            int best_j = -1;
            double best_d = cancel_tol;
            for (size_t j = 0; j < p_raw.size(); ++j) {
                if (!p_used[j]) {
                    double d = std::abs(z - p_raw[j]);
                    if (d < best_d) { best_d = d; best_j = static_cast<int>(j); }
                }
            }
            if (best_j >= 0) p_used[best_j] = true;
            else z_keep.push_back(z);
        }
        std::vector<Complex> p_keep;
        for (size_t j = 0; j < p_raw.size(); ++j) if (!p_used[j]) p_keep.push_back(p_raw[j]);
        return {p_keep, z_keep, gain};
    }

    // Converts coefficient vector syntax ("1 3 -4", "[1, 3, -4]", "1 3 K") into "s^2 + 3s - 4".
    // Leaves explicit algebraic or factored expressions ("s(s + 3)", "(s+4)(s-1)") untouched.
    static std::string normalizeBlockPolyInput(const std::string& raw_str) {
        auto trimWs = [](const std::string& str) -> std::string {
            size_t a = str.find_first_not_of(" \t\r\n");
            if (a == std::string::npos) return "";
            size_t b = str.find_last_not_of(" \t\r\n");
            return str.substr(a, b - a + 1);
        };

        std::string s = trimWs(raw_str);
        if (s.empty()) throw std::runtime_error("Polynomial cannot be empty.");

        for (char c : s) {
            if (c == 's' || c == 'S' || c == 'z' || c == 'Z' || c == 'x' || c == 'X') {
                return s;
            }
        }

        bool had_vec_delim = (s.find(',') != std::string::npos ||
                              s.find('[') != std::string::npos ||
                              s.find(']') != std::string::npos);
        std::string inner = s;
        if (!inner.empty() && inner.front() == '[' && inner.back() == ']') {
            inner = trimWs(inner.substr(1, inner.size() - 2));
        }

        std::vector<std::string> tokens;
        std::string cur;
        int paren_depth = 0;
        for (char c : inner) {
            if (c == '(') { ++paren_depth; cur.push_back(c); }
            else if (c == ')') { --paren_depth; cur.push_back(c); }
            else if (paren_depth == 0 && (std::isspace(static_cast<unsigned char>(c)) || c == ',' || c == '[' || c == ']')) {
                if (!cur.empty()) { tokens.push_back(cur); cur.clear(); }
            } else {
                cur.push_back(c);
            }
        }
        if (paren_depth != 0) throw std::runtime_error("Unmatched parentheses in polynomial.");
        if (!cur.empty()) tokens.push_back(cur);

        if (tokens.size() < 2 && !had_vec_delim) return s;
        if (tokens.empty()) throw std::runtime_error("Empty coefficient list.");

        // Do not treat scalar arithmetic sums like "2 + 3" as a coefficient vector
        for (const auto& t : tokens) {
            if (t == "+" || t == "-" || t == "*" || t == "/" || t == "^") return s;
            char first = t.front(), last = t.back();
            if (first == '*' || first == '/' || first == '^' ||
                last == '+' || last == '-' || last == '*' || last == '/' || last == '^') {
                return s;
            }
        }

        struct CoeffTerm {
            bool has_k = false;
            double num_val = 0.0;
            std::string raw_tok;
        };
        std::vector<CoeffTerm> terms;
        terms.reserve(tokens.size());

        for (const auto& t : tokens) {
            bool tk = (t.find('K') != std::string::npos || t.find('k') != std::string::npos);
            if (!tk) {
                Poly p = parsePolynomialInput(t).coeffs;
                if (p.size() > 1) return s;
                double v = p.empty() ? 0.0 : p[0].real();
                terms.push_back({false, v, t});
            } else {
                Poly p = parsePolynomialInput(substituteK(t, 1.0)).coeffs;
                if (p.size() > 1) return s;
                terms.push_back({true, 0.0, t});
            }
        }

        auto fmtNum = [](double v) -> std::string {
            if (std::abs(v - std::round(v)) <= 1e-12 && std::abs(v) < 1e15) {
                return std::to_string(static_cast<long long>(std::llround(v)));
            }
            return QString::number(v, 'g', 12).toStdString();
        };

        int deg = static_cast<int>(terms.size()) - 1;
        std::string out;
        for (int i = 0; i <= deg; ++i) {
            int pwr = deg - i;
            const auto& ct = terms[i];
            std::string var_part = (pwr == 0) ? "" : ((pwr == 1) ? "s" : ("s^" + std::to_string(pwr)));

            if (!ct.has_k) {
                if (std::abs(ct.num_val) <= 1e-14) continue;
                bool neg = (ct.num_val < 0.0);
                double av = std::abs(ct.num_val);
                std::string c_str = (pwr == 0 || std::abs(av - 1.0) > 1e-12) ? fmtNum(av) : "";
                std::string piece = c_str + var_part;
                if (out.empty()) out = (neg ? "-" : "") + piece;
                else out += (neg ? " - " : " + ") + piece;
            } else {
                std::string tok = ct.raw_tok;
                bool neg = false;
                if (!tok.empty() && tok[0] == '+') tok = tok.substr(1);
                else if (!tok.empty() && tok[0] == '-') {
                    int pd = 0;
                    bool top_add_sub = false;
                    for (size_t k = 1; k < tok.size(); ++k) {
                        if (tok[k] == '(') ++pd;
                        else if (tok[k] == ')') --pd;
                        else if (pd == 0 && (tok[k] == '+' || tok[k] == '-')) { top_add_sub = true; break; }
                    }
                    if (!top_add_sub) { neg = true; tok = tok.substr(1); }
                }

                int pd = 0;
                bool needs_parens = false;
                for (size_t k = 0; k < tok.size(); ++k) {
                    if (tok[k] == '(') ++pd;
                    else if (tok[k] == ')') --pd;
                    else if (pd == 0 && k > 0 && (tok[k] == '+' || tok[k] == '-')) { needs_parens = true; break; }
                }
                if (pwr > 0 && needs_parens) tok = "(" + tok + ")";

                std::string piece = tok + var_part;
                if (out.empty()) out = (neg ? "-" : "") + piece;
                else out += (neg ? " - " : " + ") + piece;
            }
        }
        return out.empty() ? "0" : out;
    }

    static std::string validateAndNormalizePoly(const std::string& raw_str, bool allow_zero) {
        std::string norm = normalizeBlockPolyInput(raw_str);
        Poly p1 = polyTrimRel(parsePolynomialInput(substituteK(norm, 1.0)).coeffs);
        Poly p2 = polyTrimRel(parsePolynomialInput(substituteK(norm, 1.73)).coeffs);
        if (!allow_zero && isPolyZero(p1) && isPolyZero(p2)) {
            throw std::runtime_error("Divide by zero: Den(s) cannot be 0.");
        }
        return norm;
    }

    static std::string substituteK(const std::string& expr_raw, double kv) {
        std::string sub;
        for (size_t i = 0; i < expr_raw.size(); ++i) {
            char c = expr_raw[i];
            if (c == 'K' || c == 'k') {
                bool prev = (i > 0) && (std::isdigit(static_cast<unsigned char>(expr_raw[i - 1])) || expr_raw[i - 1] == ')' || expr_raw[i - 1] == '.');
                if (prev) sub += "*";
                sub += "(" + std::to_string(kv) + ")";
                bool next = (i + 1 < expr_raw.size()) && (std::isalnum(static_cast<unsigned char>(expr_raw[i + 1])) || expr_raw[i + 1] == '(');
                if (next) sub += "*";
            } else {
                sub.push_back(c);
            }
        }
        return sub;
    }

    static bool containsSymbolK(const std::vector<DiagramNode>& nodes) {
        for (const auto& nd : nodes) {
            if (nd.kind == "BLOCK") {
                if (nd.num_str.find('K') != std::string::npos || nd.num_str.find('k') != std::string::npos ||
                    nd.den_str.find('K') != std::string::npos || nd.den_str.find('k') != std::string::npos) {
                    return true;
                }
            }
        }
        return false;
    }

    static std::string formatPoly2DSK(const Poly& p0, const Poly& p1, const Poly& p2) {
        size_t n = std::max({p0.size(), p1.size(), p2.size()});
        if (n == 0) return "0";
        auto pad = [&](const Poly& p) {
            Poly out(n, Complex(0.0, 0.0));
            for (size_t i = 0; i < p.size(); ++i) out[n - p.size() + i] = p[i];
            return out;
        };
        Poly y0 = pad(p0), y1 = pad(p1), y2 = pad(p2);

        int deg = static_cast<int>(n) - 1;
        std::string out;
        for (int i = 0; i <= deg; ++i) {
            int pwr = deg - i;
            Complex a2 = 0.5 * (y2[i] - 2.0 * y1[i] + y0[i]);
            Complex a1 = y1[i] - y0[i] - a2;
            Complex a0 = y0[i];

            SymRat sr(Poly{a2, a1, a0});
            if (sr.isZero(1e-8)) continue;

            std::string k_str = sr.toLatex("K");
            bool has_add_sub = (k_str.find('+') != std::string::npos || (k_str.find('-', 1) != std::string::npos));
            if (pwr > 0 && has_add_sub) k_str = "(" + k_str + ")";
            if (pwr > 0 && k_str == "1") k_str = "";
            else if (pwr > 0 && k_str == "-1") k_str = "-";

            std::string term = k_str;
            if (pwr > 0) {
                term += "s";
                if (pwr > 1) term += "^{" + std::to_string(pwr) + "}";
            }
            if (out.empty()) {
                out = term;
            } else if (!term.empty() && term[0] == '-' && term.find('(') != 1) {
                out += " - " + term.substr(1);
            } else {
                out += " + " + term;
            }
        }
        return out.empty() ? "0" : out;
    }

    // Analyze active signal-flow graph (R -> ... -> Y), cycle presence, and reversed-wire diagnostics
    struct ActiveGraphInfo {
        std::vector<size_t> active_nodes;
        bool has_directed_path = false;
        bool has_cycle = false;
        std::string diagnostic;
    };

    static ActiveGraphInfo analyzeTopology(
        const std::vector<DiagramNode>& nodes,
        const std::vector<DiagramEdge>& edges,
        int r_idx,
        int y_idx)
    {
        ActiveGraphInfo info;
        size_t N = nodes.size();
        std::map<std::string, size_t> id_to_idx;
        for (size_t i = 0; i < N; ++i) id_to_idx[nodes[i].id] = i;

        std::vector<std::vector<size_t>> fwd(N), rev(N);
        for (const auto& e : edges) {
            if (!id_to_idx.count(e.src_id) || !id_to_idx.count(e.dst_id)) continue;
            size_t u = id_to_idx[e.src_id];
            size_t v = id_to_idx[e.dst_id];
            if (v == static_cast<size_t>(r_idx)) continue; // INPUT R(s) has no incoming edges
            fwd[u].push_back(v);
            rev[v].push_back(u);
        }

        std::vector<bool> from_r(N, false), to_y(N, false);
        std::queue<size_t> q;
        from_r[r_idx] = true;
        q.push(static_cast<size_t>(r_idx));
        while (!q.empty()) {
            size_t u = q.front(); q.pop();
            for (size_t v : fwd[u]) if (!from_r[v]) { from_r[v] = true; q.push(v); }
        }

        to_y[y_idx] = true;
        q.push(static_cast<size_t>(y_idx));
        while (!q.empty()) {
            size_t u = q.front(); q.pop();
            for (size_t prev : rev[u]) if (!to_y[prev]) { to_y[prev] = true; q.push(prev); }
        }

        info.has_directed_path = from_r[y_idx];
        if (!info.has_directed_path) {
            // Check undirected connectivity to pinpoint reversed wires vs. missing wires
            struct UndirStep { size_t to; std::string src_lbl; std::string dst_lbl; bool reversed; };
            std::vector<std::vector<UndirStep>> undir(N);
            for (const auto& e : edges) {
                if (!id_to_idx.count(e.src_id) || !id_to_idx.count(e.dst_id)) continue;
                size_t u = id_to_idx[e.src_id];
                size_t v = id_to_idx[e.dst_id];
                undir[u].push_back({v, nodes[u].label, nodes[v].label, false});
                undir[v].push_back({u, nodes[u].label, nodes[v].label, true});
            }
            std::vector<int> parent(N, -1);
            std::vector<UndirStep> via(N);
            std::queue<size_t> uq;
            parent[r_idx] = r_idx;
            uq.push(static_cast<size_t>(r_idx));
            while (!uq.empty()) {
                size_t u = uq.front(); uq.pop();
                if (u == static_cast<size_t>(y_idx)) break;
                for (const auto& st : undir[u]) {
                    if (parent[st.to] == -1) {
                        parent[st.to] = static_cast<int>(u);
                        via[st.to] = st;
                        uq.push(st.to);
                    }
                }
            }
            if (parent[y_idx] == -1) {
                info.diagnostic = "No complete wire path connects R(s) to Y(s).";
            } else {
                std::vector<std::string> rev_list;
                for (size_t cur = static_cast<size_t>(y_idx); cur != static_cast<size_t>(r_idx); cur = static_cast<size_t>(parent[cur])) {
                    if (via[cur].reversed) {
                        rev_list.push_back(via[cur].src_lbl + " → " + via[cur].dst_lbl);
                    }
                }
                std::reverse(rev_list.begin(), rev_list.end());
                std::string joined;
                for (size_t i = 0; i < rev_list.size(); ++i) joined += (i ? ",  " : "") + rev_list[i];
                info.diagnostic = "Reversed wire(s) blocking R(s) → Y(s):  " + joined +
                                  "  (select wire & click 'Reverse Dir A⇄B').";
            }
            return info;
        }

        std::vector<bool> in_active(N, false);
        for (size_t i = 0; i < N; ++i) {
            if (from_r[i] && to_y[i]) {
                in_active[i] = true;
                info.active_nodes.push_back(i);
            }
        }

        // Cycle check on active subgraph via Kahn's topological sort
        std::map<size_t, int> indeg;
        for (size_t u : info.active_nodes) indeg[u] = 0;
        for (size_t u : info.active_nodes) {
            for (size_t v : fwd[u]) if (in_active[v]) indeg[v]++;
        }
        std::queue<size_t> tq;
        for (auto& [u, d] : indeg) if (d == 0) tq.push(u);
        size_t visited = 0;
        while (!tq.empty()) {
            size_t u = tq.front(); tq.pop();
            ++visited;
            for (size_t v : fwd[u]) {
                if (in_active[v] && --indeg[v] == 0) tq.push(v);
            }
        }
        info.has_cycle = (visited < info.active_nodes.size());
        return info;
    }

    // Exact Bareiss fraction-free polynomial Gauss-Jordan elimination on active subgraph
    static std::pair<Poly, Poly> eliminateAtK(
        const std::vector<DiagramNode>& nodes,
        const std::vector<DiagramEdge>& edges,
        int r_idx,
        int y_idx,
        double k_val,
        bool normalize_monic = true)
    {
        auto topo = analyzeTopology(nodes, edges, r_idx, y_idx);
        if (!topo.has_directed_path) {
            return {{Complex(0.0, 0.0)}, {Complex(1.0, 0.0)}};
        }

        size_t M = topo.active_nodes.size();
        std::map<std::string, size_t> id_to_local;
        for (size_t loc = 0; loc < M; ++loc) {
            id_to_local[nodes[topo.active_nodes[loc]].id] = loc;
        }
        size_t loc_r = id_to_local[nodes[r_idx].id];
        size_t loc_y = id_to_local[nodes[y_idx].id];

        std::vector<Poly> n_num(M, {Complex(1.0, 0.0)});
        std::vector<Poly> n_den(M, {Complex(1.0, 0.0)});
        for (size_t loc = 0; loc < M; ++loc) {
            const auto& nd = nodes[topo.active_nodes[loc]];
            if (nd.kind == "BLOCK") {
                std::string norm_num = normalizeBlockPolyInput(nd.num_str);
                std::string norm_den = normalizeBlockPolyInput(nd.den_str);
                n_num[loc] = polyTrimRel(parsePolynomialInput(substituteK(norm_num, k_val)).coeffs);
                n_den[loc] = polyTrimRel(parsePolynomialInput(substituteK(norm_den, k_val)).coeffs);
                if (isPolyZero(n_den[loc])) {
                    throw std::runtime_error("Block " + nd.label + " has a zero denominator.");
                }
            }
        }

        std::vector<std::vector<Poly>> aug(M, std::vector<Poly>(M + 1, {Complex(0.0, 0.0)}));
        for (size_t i = 0; i < M; ++i) aug[i][i] = n_den[i];
        aug[loc_r][M] = {Complex(1.0, 0.0)};

        for (const auto& e : edges) {
            if (!id_to_local.count(e.src_id) || !id_to_local.count(e.dst_id)) continue;
            size_t u = id_to_local[e.src_id];
            size_t v = id_to_local[e.dst_id];
            if (v == loc_r) continue;
            Poly term = polyScale(n_num[v], Complex(double(e.sign), 0.0));
            aug[v][u] = polyTrimRel(polySub(aug[v][u], term));
        }

        Poly prev_piv = {Complex(1.0, 0.0)};
        int sign_flips = 1;

        for (size_t k = 0; k < M; ++k) {
            size_t piv_row = M;
            size_t best_deg = std::numeric_limits<size_t>::max();
            for (size_t r = k; r < M; ++r) {
                if (!isPolyZero(aug[r][k])) {
                    if (aug[r][k].size() < best_deg) {
                        best_deg = aug[r][k].size();
                        piv_row = r;
                    }
                }
            }
            if (piv_row == M) {
                throw std::runtime_error("Algebraic loop / singular denominator (1 - LoopGain = 0)");
            }
            if (piv_row != k) {
                std::swap(aug[k], aug[piv_row]);
                sign_flips = -sign_flips;
            }

            Poly piv = aug[k][k];
            for (size_t i = 0; i < M; ++i) {
                if (i == k) continue;
                Poly fac = aug[i][k];
                for (size_t j = 0; j <= M; ++j) {
                    if (j == k) {
                        aug[i][j] = {Complex(0.0, 0.0)};
                        continue;
                    }
                    Poly num = polySub(polyMul(aug[i][j], piv), polyMul(aug[k][j], fac));
                    aug[i][j] = exactPolyDiv(num, prev_piv);
                }
            }
            prev_piv = piv;
        }

        Poly raw_num_T = polyTrimRel(polyScale(aug[loc_y][M], Complex(double(sign_flips), 0.0)), 1e-11);
        Poly raw_den_T = polyTrimRel(polyScale(aug[loc_y][loc_y], Complex(double(sign_flips), 0.0)), 1e-11);

        if (normalize_monic && !isPolyZero(raw_den_T)) {
            if (!isPolyZero(raw_num_T)) {
                Poly g = polyGCD(raw_num_T, raw_den_T);
                if (g.size() > 1) {
                    auto [qn, rn] = polyDivMod(raw_num_T, g);
                    auto [qd, rd] = polyDivMod(raw_den_T, g);
                    if (polyMaxNorm(rn) <= 1e-7 * polyMaxNorm(raw_num_T) &&
                        polyMaxNorm(rd) <= 1e-7 * polyMaxNorm(raw_den_T)) {
                        raw_num_T = polyTrimRel(qn, 1e-11);
                        raw_den_T = polyTrimRel(qd, 1e-11);
                    }
                }
            }
            Complex lead = raw_den_T[0];
            if (std::abs(lead) > 1e-12) {
                raw_num_T = polyTrimRel(polyScale(raw_num_T, Complex(1.0, 0.0) / lead), 1e-11);
                raw_den_T = polyTrimRel(polyScale(raw_den_T, Complex(1.0, 0.0) / lead), 1e-11);
            }
        }
        return {raw_num_T, raw_den_T};
    }

    static DiagramSolution solveDiagram(const std::vector<DiagramNode>& nodes, const std::vector<DiagramEdge>& edges) {
        DiagramSolution sol;
        size_t N = nodes.size();
        if (N == 0) throw std::runtime_error("Diagram is empty.");

        int r_idx = -1, y_idx = -1;
        for (size_t i = 0; i < N; ++i) {
            if (nodes[i].kind == "INPUT")  r_idx = static_cast<int>(i);
            if (nodes[i].kind == "OUTPUT") y_idx = static_cast<int>(i);
        }
        if (r_idx < 0 || y_idx < 0) {
            throw std::runtime_error("Diagram requires both an INPUT R(s) and OUTPUT Y(s) node.");
        }

        auto topo = analyzeTopology(nodes, edges, r_idx, y_idx);
        sol.has_feedback_loop = topo.has_cycle;
        sol.warning_msg = topo.diagnostic;

        // 1. Solve numeric transfer functions at K = 1.0
        auto [raw_num_T, raw_den_T] = eliminateAtK(nodes, edges, r_idx, y_idx, 1.0, true);
        std::tie(sol.poles_T, sol.zeros_T, sol.gain_T) = reduceRational(raw_num_T, raw_den_T);
        sol.latex_T = formatTransferFunctionLatex(sol.poles_T, sol.zeros_T, sol.gain_T, "s", "T");

        // If feedback cycle exists: G_eq(s) = T(s) / (1 - T(s)); if purely feedforward: G_eq(s) = Y(s)/R(s)
        Poly raw_den_G = topo.has_cycle ? polyTrimRel(polySub(raw_den_T, raw_num_T), 1e-11) : raw_den_T;
        if (isPolyZero(raw_den_G, 1e-11)) {
            sol.poles_G = sol.poles_T; sol.zeros_G = sol.zeros_T; sol.gain_G = sol.gain_T;
        } else {
            std::tie(sol.poles_G, sol.zeros_G, sol.gain_G) = reduceRational(raw_num_T, raw_den_G);
        }
        sol.latex_G = formatTransferFunctionLatex(sol.poles_G, sol.zeros_G, sol.gain_G, "s", "G_{\\mathrm{eq}}");

        // 2. If any block contains symbolic 'K', use un-normalized exact Bareiss polynomials at K = 0, 1, 2
        if (containsSymbolK(nodes) && topo.has_directed_path) {
            auto [n0, d0] = eliminateAtK(nodes, edges, r_idx, y_idx, 0.0, false);
            auto [n1, d1] = eliminateAtK(nodes, edges, r_idx, y_idx, 1.0, false);
            auto [n2, d2] = eliminateAtK(nodes, edges, r_idx, y_idx, 2.0, false);

            // Normalize by constant leading denominator coeff when K does not alter highest s-power
            if (!d0.empty() && d0.size() == d1.size() && d1.size() == d2.size() &&
                std::abs(d0[0] - d1[0]) < 1e-9 && std::abs(d1[0] - d2[0]) < 1e-9 && std::abs(d1[0]) > 1e-12) {
                Complex inv_lead = Complex(1.0, 0.0) / d1[0];
                n0 = polyScale(n0, inv_lead); d0 = polyScale(d0, inv_lead);
                n1 = polyScale(n1, inv_lead); d1 = polyScale(d1, inv_lead);
                n2 = polyScale(n2, inv_lead); d2 = polyScale(d2, inv_lead);
            }

            std::string sym_num_T = formatPoly2DSK(n0, n1, n2);
            std::string sym_den_T = formatPoly2DSK(d0, d1, d2);
            sol.latex_T = "T(s, K) = \\frac{" + sym_num_T + "}{" + sym_den_T + "}";

            Poly dg0 = topo.has_cycle ? polySub(d0, n0) : d0;
            Poly dg1 = topo.has_cycle ? polySub(d1, n1) : d1;
            Poly dg2 = topo.has_cycle ? polySub(d2, n2) : d2;
            std::string sym_den_G = formatPoly2DSK(dg0, dg1, dg2);
            sol.latex_G = "G_{\\mathrm{eq}}(s, K) = \\frac{" + sym_num_T + "}{" + sym_den_G + "}";
        }

        return sol;
    }
};

class BlockDiagramCanvas : public QWidget {
    Q_OBJECT
public:
    std::vector<DiagramNode>* nodes = nullptr;
    std::vector<DiagramEdge>* edges = nullptr;
    std::string selected_node_id;
    std::string selected_edge_id;
    std::string wire_src_id;
    int next_edge_seq = 100;

    std::function<void(const std::string&)> onNodeSelected;
    std::function<void(const std::string&)> onEdgeSelected;
    std::function<void()> onTopologyModified;

    explicit BlockDiagramCanvas(QWidget* parent = nullptr) : QWidget(parent) {
        setMinimumSize(260, 240);
        setCursor(Qt::OpenHandCursor);
        setFocusPolicy(Qt::ClickFocus);
        setMouseTracking(true);
        grabGesture(Qt::PinchGesture);
    }

    QPointF worldToScreen(QPointF w) const {
        return QPointF(w.x() * zoom + pan_offset.x(), w.y() * zoom + pan_offset.y());
    }

    QPointF screenToWorld(QPointF s) const {
        return QPointF((s.x() - pan_offset.x()) / zoom, (s.y() - pan_offset.y()) / zoom);
    }

    QPointF viewportCenterWorld() const {
        return screenToWorld(QPointF(width() * 0.5, height() * 0.5));
    }

    QPointF currentZoomAnchor() const {
        if (has_cursor_pos && rect().contains(last_cursor_px.toPoint())) {
            return last_cursor_px;
        }
        QPoint local_pt = mapFromGlobal(QCursor::pos());
        if (rect().contains(local_pt)) {
            return QPointF(local_pt);
        }
        return QPointF(width() * 0.5, height() * 0.5);
    }

    // Matches ComplexPlaneCanvas / TimeResponseCanvas convention: factor < 1 zooms IN, factor > 1 zooms OUT
    void zoomAt(double view_span_factor, QPointF anchor_px) {
        if (!user_view_set) computeAutoFitView();
        user_view_set = true;

        QPointF anchor_world = screenToWorld(anchor_px);
        double scale_mult = (view_span_factor > 1e-6) ? (1.0 / view_span_factor) : 1.0;
        zoom = std::clamp(zoom * scale_mult, 0.25, 4.0);
        pan_offset = anchor_px - anchor_world * zoom;
        update();
    }

    void zoomKeyboard(bool zoom_in) {
        zoomAt(zoom_in ? 0.82 : 1.22, currentZoomAnchor());
    }

    void panByFraction(double frac_x, double frac_y) {
        if (!user_view_set) computeAutoFitView();
        user_view_set = true;
        pan_offset.rx() -= frac_x * width();
        pan_offset.ry() += frac_y * height();
        update();
    }

    void resetView() {
        user_view_set = false;
        wire_src_id.clear();
        update();
    }

protected:
    bool user_view_set = false;
    double zoom = 1.0;
    QPointF pan_offset = QPointF(0.0, 0.0);

    std::string drag_node_id;
    QPointF drag_offset_world;

    bool panning = false;
    bool left_bg_pan = false;
    bool left_bg_moved = false;
    bool right_press_active = false;
    bool right_pan_started = false;
    QPointF press_start_px;
    QPointF pan_last_px;

    bool has_cursor_pos = false;
    QPointF last_cursor_px;

    static double blockHalfWidth(const DiagramNode& n) {
        size_t max_chars = std::max({n.label.size(), n.num_str.size(), n.den_str.size()});
        return std::clamp(max_chars * 3.8 + 14.0, 56.0, 130.0);
    }

    void computeAutoFitView() {
        if (!nodes || nodes->empty() || width() < 40 || height() < 40) {
            zoom = 1.0;
            pan_offset = QPointF(0.0, 0.0);
            return;
        }

        double min_x = 1e9, max_x = -1e9, min_y = 1e9, max_y = -1e9;
        std::map<std::string, DiagramNode> nmap;
        for (const auto& n : *nodes) {
            nmap[n.id] = n;
            double hw = (n.kind == "BLOCK") ? (blockHalfWidth(n) + 8.0) : ((n.kind == "SUM") ? 28.0 : 42.0);
            double hh = (n.kind == "BLOCK") ? 36.0 : ((n.kind == "SUM") ? 28.0 : 26.0);
            min_x = std::min(min_x, n.x - hw);
            max_x = std::max(max_x, n.x + hw);
            min_y = std::min(min_y, n.y - hh);
            max_y = std::max(max_y, n.y + hh);
        }
        if (edges) {
            for (const auto& e : *edges) {
                if (nmap.count(e.src_id) && nmap.count(e.dst_id)) {
                    const auto& u = nmap[e.src_id];
                    const auto& v = nmap[e.dst_id];
                    if (isFeedbackDropEdge(u, v)) {
                        max_y = std::max(max_y, std::max(u.y, v.y) + 105.0);
                    }
                }
            }
        }

        double pad = 36.0;
        double box_w = std::max(160.0, max_x - min_x);
        double box_h = std::max(120.0, max_y - min_y);
        double avail_w = std::max(80.0, width() - 2.0 * pad);
        double avail_h = std::max(80.0, height() - 2.0 * pad);

        zoom = std::clamp(std::min(avail_w / box_w, avail_h / box_h), 0.30, 1.18);
        double cx = 0.5 * (min_x + max_x);
        double cy = 0.5 * (min_y + max_y);
        pan_offset = QPointF(width() * 0.5 - cx * zoom, height() * 0.5 - cy * zoom);
    }

    static bool isFeedbackDropEdge(const DiagramNode& u, const DiagramNode& v) {
        return (u.x > v.x + 20.0 && std::abs(u.y - v.y) < 55.0);
    }

    static QPointF edgeMidpoint(const DiagramNode& u, const DiagramNode& v) {
        if (isFeedbackDropEdge(u, v)) {
            return QPointF(0.5 * (u.x + v.x), std::max(u.y, v.y) + 85.0);
        }
        return QPointF(0.5 * (u.x + v.x), 0.5 * (u.y + v.y));
    }

    // Exact point where an incoming ray from `from_pt` meets the outer border of `nd`
    static QPointF nodeBorderPoint(const DiagramNode& nd, QPointF from_pt) {
        double dx = from_pt.x() - nd.x;
        double dy = from_pt.y() - nd.y;
        double len = std::hypot(dx, dy);
        if (len < 1e-3) return QPointF(nd.x, nd.y);
        double ux = dx / len, uy = dy / len;

        if (nd.kind == "SUM") {
            return QPointF(nd.x + ux * 20.5, nd.y + uy * 20.5);
        }
        if (nd.kind == "BRANCH") {
            return QPointF(nd.x + ux * 7.0, nd.y + uy * 7.0);
        }
        double hw = (nd.kind == "BLOCK") ? (blockHalfWidth(nd) + 0.5) : 34.5;
        double hh = (nd.kind == "BLOCK") ? 28.5 : 18.5;
        double tx = (std::abs(ux) > 1e-6) ? (hw / std::abs(ux)) : 1e9;
        double ty = (std::abs(uy) > 1e-6) ? (hh / std::abs(uy)) : 1e9;
        double t = std::min(tx, ty);
        return QPointF(nd.x + ux * t, nd.y + uy * t);
    }

    static void drawArrowHead(QPainter& p, QPointF from_pt, QPointF tip_pt, const QColor& col, double sz = 9.5) {
        double dx = tip_pt.x() - from_pt.x();
        double dy = tip_pt.y() - from_pt.y();
        double len = std::hypot(dx, dy);
        if (len < 1e-3) return;
        double ux = dx / len, uy = dy / len;
        double px = -uy, py = ux;
        double wing = sz * 0.46;

        QPointF base(tip_pt.x() - ux * sz, tip_pt.y() - uy * sz);
        QPolygonF tri;
        tri << tip_pt
            << QPointF(base.x() + px * wing, base.y() + py * wing)
            << QPointF(base.x() + ux * (sz * 0.22), base.y() + uy * (sz * 0.22))
            << QPointF(base.x() - px * wing, base.y() - py * wing);

        p.save();
        p.setPen(QPen(col, 1.0));
        p.setBrush(col);
        p.drawPolygon(tri);
        p.restore();
    }

    static double distToSegment(QPointF pt, QPointF a, QPointF b) {
        double vx = b.x() - a.x(), vy = b.y() - a.y();
        double l2 = vx * vx + vy * vy;
        if (l2 < 1e-6) return std::hypot(pt.x() - a.x(), pt.y() - a.y());
        double t = std::clamp(((pt.x() - a.x()) * vx + (pt.y() - a.y()) * vy) / l2, 0.0, 1.0);
        return std::hypot(pt.x() - (a.x() + t * vx), pt.y() - (a.y() + t * vy));
    }

    DiagramNode* hitNode(QPointF wpt) {
        if (!nodes) return nullptr;
        for (auto it = nodes->rbegin(); it != nodes->rend(); ++it) {
            if (it->kind == "BLOCK" && std::abs(wpt.x() - it->x) <= (blockHalfWidth(*it) + 2.0) && std::abs(wpt.y() - it->y) <= 30) return &(*it);
            if ((it->kind == "INPUT" || it->kind == "OUTPUT") && std::abs(wpt.x() - it->x) <= 36 && std::abs(wpt.y() - it->y) <= 20) return &(*it);
            if (it->kind == "SUM" && std::hypot(wpt.x() - it->x, wpt.y() - it->y) <= 22) return &(*it);
            if (it->kind == "BRANCH" && std::hypot(wpt.x() - it->x, wpt.y() - it->y) <= 14) return &(*it);
        }
        return nullptr;
    }

    DiagramEdge* hitEdge(QPointF wpt) {
        if (!nodes || !edges) return nullptr;
        std::map<std::string, DiagramNode> nmap;
        for (const auto& n : *nodes) nmap[n.id] = n;
        double hit_tol = std::max(8.0, 9.0 / zoom);

        // 1. Priority check on +/- sign badges
        for (auto& e : *edges) {
            if (!nmap.count(e.src_id) || !nmap.count(e.dst_id)) continue;
            QPointF m = edgeMidpoint(nmap[e.src_id], nmap[e.dst_id]);
            if (std::hypot(wpt.x() - m.x(), wpt.y() - m.y()) <= std::max(14.0, 14.0 / zoom)) return &e;
        }
        // 2. Hit-test along wire segments
        for (auto& e : *edges) {
            if (!nmap.count(e.src_id) || !nmap.count(e.dst_id)) continue;
            const auto& u = nmap[e.src_id];
            const auto& v = nmap[e.dst_id];
            if (isFeedbackDropEdge(u, v)) {
                double my = std::max(u.y, v.y) + 85.0;
                QPointF p0(u.x, u.y), p1(u.x, my), p2(v.x, my), p3(v.x, v.y);
                if (distToSegment(wpt, p0, p1) <= hit_tol ||
                    distToSegment(wpt, p1, p2) <= hit_tol ||
                    distToSegment(wpt, p2, p3) <= hit_tol) return &e;
            } else {
                if (distToSegment(wpt, QPointF(u.x, u.y), QPointF(v.x, v.y)) <= hit_tol) return &e;
            }
        }
        return nullptr;
    }

    void handleWireClickOnNode(DiagramNode* hn) {
        if (!hn || !nodes || !edges) return;
        if (wire_src_id.empty()) {
            wire_src_id = hn->id;
            update();
            return;
        }
        if (wire_src_id != hn->id) {
            std::string s_id = wire_src_id;
            std::string d_id = hn->id;

            // Enforce terminal port rules: INPUT R(s) is source-only; OUTPUT Y(s) is sink-only
            std::string s_kind, d_kind;
            for (const auto& n : *nodes) {
                if (n.id == s_id) s_kind = n.kind;
                if (n.id == d_id) d_kind = n.kind;
            }
            if (d_kind == "INPUT" || s_kind == "OUTPUT") {
                std::swap(s_id, d_id);
            }

            bool found = false;
            for (auto& ed : *edges) {
                if (ed.src_id == s_id && ed.dst_id == d_id) {
                    ed.sign = -ed.sign;
                    selected_edge_id = ed.id;
                    selected_node_id.clear();
                    if (onEdgeSelected) onEdgeSelected(ed.id);
                    found = true;
                    break;
                }
            }
            if (!found) {
                std::string new_id = "E" + std::to_string(++next_edge_seq);
                edges->push_back({new_id, s_id, d_id, +1});
                selected_edge_id = new_id;
                selected_node_id.clear();
                if (onEdgeSelected) onEdgeSelected(new_id);
            }
            if (onTopologyModified) onTopologyModified();
        }
        wire_src_id.clear();
        update();
    }

    void paintEvent(QPaintEvent*) override {
        if (!user_view_set) computeAutoFitView();

        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(rect(), QColor(Theme::BG_PLOT));

        // Draw zoom/pan-aware infinite world grid
        QPointF w_tl = screenToWorld(QPointF(0, 0));
        QPointF w_br = screenToWorld(QPointF(width(), height()));
        double grid_step = 40.0;
        if (zoom < 0.45) grid_step = 80.0;

        p.save();
        p.translate(pan_offset);
        p.scale(zoom, zoom);

        p.setPen(QPen(QColor(Theme::GRID_MAJOR), 1.0 / zoom));
        double gx0 = std::floor(w_tl.x() / grid_step) * grid_step;
        double gy0 = std::floor(w_tl.y() / grid_step) * grid_step;
        for (double gx = gx0; gx <= w_br.x() + grid_step; gx += grid_step) {
            p.drawLine(QPointF(gx, w_tl.y()), QPointF(gx, w_br.y()));
        }
        for (double gy = gy0; gy <= w_br.y() + grid_step; gy += grid_step) {
            p.drawLine(QPointF(w_tl.x(), gy), QPointF(w_br.x(), gy));
        }

        if (!nodes || !edges) {
            p.restore();
            return;
        }

        std::map<std::string, DiagramNode> nmap;
        for (const auto& n : *nodes) nmap[n.id] = n;

        // Draw live dashed preview wire while wiring from source node A
        if (!wire_src_id.empty() && nmap.count(wire_src_id) && has_cursor_pos) {
            const auto& src_n = nmap[wire_src_id];
            QPointF cur_w = screenToWorld(last_cursor_px);
            QPen preview_pen(QColor(Theme::ACCENT_OPEN), 1.8, Qt::DashLine);
            p.setPen(preview_pen);
            p.drawLine(QPointF(src_n.x, src_n.y), cur_w);
            drawArrowHead(p, QPointF(src_n.x, src_n.y), cur_w, QColor(Theme::ACCENT_OPEN), 9.0);
        }

        // Draw Directed Wires with Arrowheads
        for (const auto& e : *edges) {
            if (!nmap.count(e.src_id) || !nmap.count(e.dst_id)) continue;
            const auto& u = nmap[e.src_id];
            const auto& v = nmap[e.dst_id];
            bool is_sel = (e.id == selected_edge_id);
            QColor col(is_sel ? Theme::ACCENT_OPEN : (e.sign < 0 ? Theme::ACCENT_POLE : Theme::ACCENT_ZERO));
            p.setPen(QPen(col, is_sel ? 2.8 : 1.9));
            p.setBrush(Qt::NoBrush);

            QPointF mid;
            if (isFeedbackDropEdge(u, v)) {
                double my = std::max(u.y, v.y) + 85.0;
                QPainterPath path;
                path.moveTo(u.x, u.y);
                path.lineTo(u.x, my);
                path.lineTo(v.x, my);
                path.lineTo(v.x, v.y);
                p.drawPath(path);
                mid = QPointF(0.5 * (u.x + v.x), my);

                // Destination arrowhead + directional chevron along bottom feedback run
                QPointF entry_from(v.x, my);
                QPointF tip = nodeBorderPoint(v, entry_from);
                drawArrowHead(p, entry_from, tip, col, 9.5);
                if (std::abs(u.x - v.x) > 90.0) {
                    QPointF leg_tip(0.5 * (u.x + v.x) - 24.0, my);
                    drawArrowHead(p, QPointF(u.x, my), leg_tip, col, 8.0);
                }
            } else {
                p.drawLine(QPointF(u.x, u.y), QPointF(v.x, v.y));
                mid = QPointF(0.5 * (u.x + v.x), 0.5 * (u.y + v.y));
                QPointF tip = nodeBorderPoint(v, QPointF(u.x, u.y));
                drawArrowHead(p, QPointF(u.x, u.y), tip, col, 9.5);
            }

            p.setBrush(QColor(Theme::BG_PANEL));
            p.setPen(QPen(col, is_sel ? 2.0 : 1.4));
            p.drawEllipse(mid, 10, 10);
            p.setFont(QFont("Monospace", 10, QFont::Bold));
            p.drawText(QRectF(mid.x() - 10, mid.y() - 10, 20, 20), Qt::AlignCenter, e.sign >= 0 ? "+" : "−");
        }

        // Draw Nodes
        for (const auto& n : *nodes) {
            bool is_sel = (n.id == selected_node_id);
            bool is_w = (n.id == wire_src_id);
            QColor out_col(is_w ? Theme::ACCENT_OPEN : (is_sel ? "#ffffff" : Theme::ACCENT_ZERO));
            double lw = (is_sel || is_w) ? 2.6 : 1.6;

            if (n.kind == "BLOCK") {
                double hw = blockHalfWidth(n);
                QRectF r(n.x - hw, n.y - 28, 2.0 * hw, 56);
                p.setBrush(QColor(Theme::BG_PANEL_ALT));
                p.setPen(QPen(out_col, lw));
                p.drawRoundedRect(r, 4, 4);

                p.setPen(QColor(Theme::ACCENT_PID));
                p.setFont(QFont("Sans", 8, QFont::Bold));
                p.drawText(QRectF(n.x - hw + 4, n.y - 26, 2.0 * hw - 8, 14), Qt::AlignCenter, QString::fromStdString(n.label));

                p.setPen(QColor(Theme::TEXT_PRIMARY));
                p.setFont(QFont("Monospace", 9, QFont::Bold));
                p.drawText(QRectF(n.x - hw + 4, n.y - 12, 2.0 * hw - 8, 14), Qt::AlignCenter, QString::fromStdString(n.num_str));

                p.setPen(QPen(QColor(Theme::TEXT_SECONDARY), 1.2));
                p.drawLine(QPointF(n.x - hw + 10, n.y + 4), QPointF(n.x + hw - 10, n.y + 4));

                p.setPen(QColor(Theme::ACCENT_POLE));
                p.drawText(QRectF(n.x - hw + 4, n.y + 6, 2.0 * hw - 8, 16), Qt::AlignCenter, QString::fromStdString(n.den_str));
            } else if (n.kind == "SUM") {
                p.setBrush(QColor(Theme::BG_PANEL_ALT));
                p.setPen(QPen(is_w ? QColor(Theme::ACCENT_OPEN) : (is_sel ? QColor("#ffffff") : QColor(Theme::ACCENT_PID)), lw));
                p.drawEllipse(QPointF(n.x, n.y), 20, 20);
                p.setFont(QFont("Sans", 12, QFont::Bold));
                p.drawText(QRectF(n.x - 20, n.y - 20, 40, 40), Qt::AlignCenter, "Σ");
            } else if (n.kind == "BRANCH") {
                p.setBrush(QColor(is_w ? Theme::ACCENT_OPEN : Theme::ACCENT_LOCUS));
                p.setPen(QPen((is_sel || is_w) ? QColor("#ffffff") : QColor(Theme::ACCENT_LOCUS), (is_sel || is_w) ? 2.2 : 1.5));
                p.drawEllipse(QPointF(n.x, n.y), 6.5, 6.5);
            } else {
                QColor c(n.kind == "INPUT" ? Theme::ACCENT_PID : Theme::ACCENT_LOCUS);
                QRectF r(n.x - 34, n.y - 18, 68, 36);
                p.setBrush(QColor(Theme::BG_INPUT));
                p.setPen(QPen(is_w ? QColor(Theme::ACCENT_OPEN) : (is_sel ? QColor("#ffffff") : c), lw));
                p.drawRoundedRect(r, 4, 4);
                p.setPen(c);
                p.setFont(QFont("Monospace", 10, QFont::Bold));
                p.drawText(r, Qt::AlignCenter, QString::fromStdString(n.label));
            }
        }

        p.restore();

        // Subtle zoom indicator badge in bottom-right corner when zoomed
        if (std::abs(zoom - 1.0) > 0.02 || !wire_src_id.empty()) {
            p.setFont(QFont("Monospace", 9, QFont::Bold));
            QString hud = !wire_src_id.empty()
                ? QString("Wiring from %1 → Click target node (Esc to cancel)  •  Zoom: %2%")
                      .arg(QString::fromStdString(wire_src_id))
                      .arg(int(std::round(zoom * 100.0)))
                : QString("Zoom: %1%").arg(int(std::round(zoom * 100.0)));
            p.setPen(QColor(!wire_src_id.empty() ? Theme::ACCENT_OPEN : Theme::TEXT_SECONDARY));
            p.drawText(rect().adjusted(10, 6, -12, -8), Qt::AlignBottom | Qt::AlignRight, hud);
        }
    }

    bool event(QEvent* ev) override {
        if (ev->type() == QEvent::NativeGesture) {
            auto* nge = static_cast<QNativeGestureEvent*>(ev);
            if (nge->gestureType() == Qt::ZoomNativeGesture) {
                double factor = std::clamp(1.0 - nge->value(), 0.5, 2.0);
                zoomAt(factor, nge->position());
                return true;
            }
        }
        return QWidget::event(ev);
    }

    void leaveEvent(QEvent* e) override {
        has_cursor_pos = false;
        if (!wire_src_id.empty()) update();
        QWidget::leaveEvent(e);
    }

    void wheelEvent(QWheelEvent* e) override {
        double dy = !e->pixelDelta().isNull()
            ? (e->pixelDelta().y() * 1.5)
            : double(e->angleDelta().y());
        if (std::abs(dy) < 1e-6) return;

        double factor = std::pow(0.82, dy / 120.0);
        zoomAt(factor, e->position());
        e->accept();
    }

    void mouseDoubleClickEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton) {
            QPointF wpt = screenToWorld(e->position());
            if (auto* he = hitEdge(wpt)) {
                he->sign = -he->sign;
                selected_edge_id = he->id;
                selected_node_id.clear();
                if (onEdgeSelected) onEdgeSelected(he->id);
                if (onTopologyModified) onTopologyModified();
                update();
                e->accept();
                return;
            }
        }
        QWidget::mouseDoubleClickEvent(e);
    }

    void mousePressEvent(QMouseEvent* e) override {
        setFocus();
        if (!user_view_set) computeAutoFitView();
        last_cursor_px = e->position();
        has_cursor_pos = true;
        QPointF wpt = screenToWorld(e->position());

        // Middle-Drag or Ctrl+Left-Drag always pans camera
        if (e->button() == Qt::MiddleButton ||
            (e->button() == Qt::LeftButton && (e->modifiers() & Qt::ControlModifier))) {
            user_view_set = true;
            panning = true;
            pan_last_px = e->position();
            setCursor(Qt::ClosedHandCursor);
            return;
        }

        // Right-Button: drag > 5px pans camera; stationary click on node wires A -> B
        if (e->button() == Qt::RightButton) {
            right_press_active = true;
            right_pan_started = false;
            press_start_px = e->position();
            pan_last_px = e->position();
            return;
        }

        // Shift + Left-Click wires A -> B
        if ((e->modifiers() & Qt::ShiftModifier) && e->button() == Qt::LeftButton) {
            if (auto* hn = hitNode(wpt)) {
                handleWireClickOnNode(hn);
            } else {
                wire_src_id.clear();
                update();
            }
            return;
        }

        if (e->button() == Qt::LeftButton) {
            // If a wire source was armed, clicking a node completes the wire
            if (!wire_src_id.empty()) {
                if (auto* hn = hitNode(wpt)) {
                    handleWireClickOnNode(hn);
                    return;
                }
                wire_src_id.clear();
            }

            if (auto* hn = hitNode(wpt)) {
                selected_node_id = hn->id;
                selected_edge_id.clear();
                drag_node_id = hn->id;
                user_view_set = true;
                drag_offset_world = QPointF(wpt.x() - hn->x, wpt.y() - hn->y);
                setCursor(Qt::ClosedHandCursor);
                if (onNodeSelected) onNodeSelected(hn->id);
                update();
                return;
            }
            if (auto* he = hitEdge(wpt)) {
                selected_edge_id = he->id;
                selected_node_id.clear();
                if (onEdgeSelected) onEdgeSelected(he->id);
                update();
                return;
            }

            // Left-drag on empty background pans the canvas
            left_bg_pan = true;
            left_bg_moved = false;
            press_start_px = e->position();
            pan_last_px = e->position();
            setCursor(Qt::ClosedHandCursor);
        }
    }

    void mouseMoveEvent(QMouseEvent* e) override {
        last_cursor_px = e->position();
        has_cursor_pos = true;

        if (panning) {
            QPointF delta = e->position() - pan_last_px;
            pan_offset += delta;
            pan_last_px = e->position();
            update();
            return;
        }

        if (right_press_active) {
            if (!right_pan_started && (e->position() - press_start_px).manhattanLength() > 5.0) {
                right_pan_started = true;
                user_view_set = true;
                setCursor(Qt::ClosedHandCursor);
            }
            if (right_pan_started) {
                pan_offset += (e->position() - pan_last_px);
                pan_last_px = e->position();
                update();
                return;
            }
        }

        if (!drag_node_id.empty() && (e->buttons() & Qt::LeftButton)) {
            QPointF wpt = screenToWorld(e->position());
            for (auto& n : *nodes) {
                if (n.id == drag_node_id) {
                    n.x = wpt.x() - drag_offset_world.x();
                    n.y = wpt.y() - drag_offset_world.y();
                    break;
                }
            }
            update();
            return;
        }

        if (left_bg_pan && (e->buttons() & Qt::LeftButton)) {
            if (!left_bg_moved && (e->position() - press_start_px).manhattanLength() > 3.0) {
                left_bg_moved = true;
                user_view_set = true;
            }
            if (left_bg_moved) {
                pan_offset += (e->position() - pan_last_px);
                pan_last_px = e->position();
                update();
                return;
            }
        }

        // Update cursor feedback on hover & live wire preview
        QPointF wpt = screenToWorld(e->position());
        if (hitNode(wpt) || hitEdge(wpt)) setCursor(Qt::PointingHandCursor);
        else setCursor(Qt::OpenHandCursor);

        if (!wire_src_id.empty()) update();
    }

    void mouseReleaseEvent(QMouseEvent* e) override {
        if (e->button() == Qt::RightButton && right_press_active) {
            if (!right_pan_started) {
                QPointF wpt = screenToWorld(e->position());
                if (auto* hn = hitNode(wpt)) {
                    handleWireClickOnNode(hn);
                } else {
                    wire_src_id.clear();
                    update();
                }
            }
            right_press_active = false;
            right_pan_started = false;
        }

        if (e->button() == Qt::LeftButton && left_bg_pan) {
            if (!left_bg_moved) {
                wire_src_id.clear();
                selected_edge_id.clear();
                update();
            }
            left_bg_pan = false;
            left_bg_moved = false;
        }

        panning = false;
        drag_node_id.clear();

        QPointF wpt = screenToWorld(e->position());
        setCursor((hitNode(wpt) || hitEdge(wpt)) ? Qt::PointingHandCursor : Qt::OpenHandCursor);
    }

    void keyPressEvent(QKeyEvent* e) override {
        switch (e->key()) {
            case Qt::Key_Escape:
                wire_src_id.clear();
                update();
                e->accept();
                return;
            case Qt::Key_Plus:
            case Qt::Key_Equal:
            case Qt::Key_BracketRight:
                zoomKeyboard(true);
                e->accept();
                return;
            case Qt::Key_Minus:
            case Qt::Key_Underscore:
            case Qt::Key_BracketLeft:
                zoomKeyboard(false);
                e->accept();
                return;
            case Qt::Key_0:
            case Qt::Key_R:
                resetView();
                e->accept();
                return;
            case Qt::Key_Left:
                panByFraction(-0.08, 0.0); e->accept(); return;
            case Qt::Key_Right:
                panByFraction(0.08, 0.0);  e->accept(); return;
            case Qt::Key_Up:
                panByFraction(0.0, 0.08);  e->accept(); return;
            case Qt::Key_Down:
                panByFraction(0.0, -0.08); e->accept(); return;
            default:
                QWidget::keyPressEvent(e);
        }
    }
};