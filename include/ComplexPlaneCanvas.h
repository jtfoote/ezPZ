#pragma once
#include "CoreAndWidgets.h"

#include <QKeyEvent>
#include <QNativeGestureEvent>

enum class SecondOrderValidity { None, Valid, Marginal, Invalid };

struct SecondOrderApproxReport {
    SecondOrderValidity status = SecondOrderValidity::None;
    bool has_dom_pair = false;
    Complex dom_pole = {0.0, 0.0}; // Upper-half-plane dominant pole (-sigma_d + j*omega_d)
    double sigma_d = 0.0;
    double omega_d = 0.0;
    double omega_n = 0.0;
    double zeta = 0.0;
    double min_ratio = std::numeric_limits<double>::infinity();
    bool has_violator = false;
    Complex violator_pt = {0.0, 0.0};
    std::vector<std::pair<Complex, Complex>> dipoles; // Canceled (pole, zero) pairs
    QString badge_text;
    QString summary_text;
};

inline SecondOrderApproxReport analyzeSecondOrderApprox(
    const std::vector<Complex>& cl_poles,
    const std::vector<Complex>& cl_zeros)
{
    SecondOrderApproxReport r;
    if (cl_poles.empty()) return r;

    // 1. Strict closed-loop stability check across all algebraic poles
    for (const auto& p : cl_poles) {
        if (p.real() >= -1e-6) {
            r.status = SecondOrderValidity::Invalid;
            r.badge_text = "✖ Invalid (Unstable/Marginal)";
            r.summary_text = QString("✖ 2nd-Order Invalid: Closed-loop pole s = %1 has Re(s) ≥ 0.")
                .arg(QString::fromStdString(PRECISION.fmtComplex(p)));
            return r;
        }
    }

    std::vector<bool> p_canc(cl_poles.size(), false);
    std::vector<bool> z_canc(cl_zeros.size(), false);

    auto findConjIdx = [](const std::vector<Complex>& vec, const std::vector<bool>& used, size_t self_i) -> int {
        Complex target = std::conj(vec[self_i]);
        int best = -1;
        double best_d = 1e-3 * std::max(1.0, std::abs(vec[self_i]));
        for (size_t i = 0; i < vec.size(); ++i) {
            if (i == self_i || used[i]) continue;
            double d = std::abs(vec[i] - target);
            if (d < best_d) { best_d = d; best = static_cast<int>(i); }
        }
        return best;
    };

    // 2A. Pass 1: Exact / near-exact pole-zero cancellations
    for (size_t zi = 0; zi < cl_zeros.size(); ++zi) {
        if (z_canc[zi]) continue;
        const Complex& z = cl_zeros[zi];
        if (std::abs(z.imag()) <= 1e-4) {
            int best_p = -1;
            double best_d = 1e30;
            for (size_t pi = 0; pi < cl_poles.size(); ++pi) {
                if (!p_canc[pi] && std::abs(cl_poles[pi].imag()) <= 1e-4) {
                    double d = std::abs(cl_poles[pi] - z);
                    if (d < best_d) { best_d = d; best_p = static_cast<int>(pi); }
                }
            }
            if (best_p >= 0 && best_d <= 1e-2 * std::max(1.0, std::abs(cl_poles[static_cast<size_t>(best_p)]))) {
                p_canc[static_cast<size_t>(best_p)] = true;
                z_canc[zi] = true;
                r.dipoles.push_back({cl_poles[static_cast<size_t>(best_p)], z});
            }
        } else if (z.imag() > 1e-4) {
            int z_conj = findConjIdx(cl_zeros, z_canc, zi);
            if (z_conj < 0) continue;
            int best_p = -1, best_p_conj = -1;
            double best_d = 1e30;
            for (size_t pi = 0; pi < cl_poles.size(); ++pi) {
                if (!p_canc[pi] && cl_poles[pi].imag() > 1e-4) {
                    int pc = findConjIdx(cl_poles, p_canc, pi);
                    if (pc >= 0) {
                        double d = std::abs(cl_poles[pi] - z);
                        if (d < best_d) { best_d = d; best_p = static_cast<int>(pi); best_p_conj = pc; }
                    }
                }
            }
            if (best_p >= 0 && best_d <= 1e-2 * std::max(1.0, std::abs(cl_poles[static_cast<size_t>(best_p)]))) {
                p_canc[static_cast<size_t>(best_p)] = true;
                p_canc[static_cast<size_t>(best_p_conj)] = true;
                z_canc[zi] = true;
                z_canc[static_cast<size_t>(z_conj)] = true;
                r.dipoles.push_back({cl_poles[static_cast<size_t>(best_p)], z});
                r.dipoles.push_back({cl_poles[static_cast<size_t>(best_p_conj)], cl_zeros[static_cast<size_t>(z_conj)]});
            }
        }
    }

    // 2B. Pass 2: Relative dipole cancellation (|p - z| <= 0.10 * |s_dom - p|, e.g. Lag / PI dipoles)
    bool changed = true;
    while (changed) {
        changed = false;
        for (size_t zi = 0; zi < cl_zeros.size(); ++zi) {
            if (z_canc[zi]) continue;
            const Complex& z = cl_zeros[zi];
            if (std::abs(z.imag()) <= 1e-4) {
                int best_p = -1;
                double best_d = 1e30;
                for (size_t pi = 0; pi < cl_poles.size(); ++pi) {
                    if (!p_canc[pi] && std::abs(cl_poles[pi].imag()) <= 1e-4) {
                        double d = std::abs(cl_poles[pi] - z);
                        if (d < best_d) { best_d = d; best_p = static_cast<int>(pi); }
                    }
                }
                if (best_p >= 0) {
                    bool has_ref = false;
                    Complex s_ref = {0.0, 0.0};
                    for (size_t k = 0; k < cl_poles.size(); ++k) {
                        if (!p_canc[k] && static_cast<int>(k) != best_p) {
                            if (!has_ref || cl_poles[k].real() > s_ref.real()) {
                                s_ref = cl_poles[k];
                                has_ref = true;
                            }
                        }
                    }
                    if (has_ref && best_d <= 0.10 * std::abs(s_ref - cl_poles[static_cast<size_t>(best_p)])) {
                        p_canc[static_cast<size_t>(best_p)] = true;
                        z_canc[zi] = true;
                        r.dipoles.push_back({cl_poles[static_cast<size_t>(best_p)], z});
                        changed = true;
                        break;
                    }
                }
            }
        }
    }

    std::vector<Complex> unc_poles, unc_zeros;
    for (size_t i = 0; i < cl_poles.size(); ++i) if (!p_canc[i]) unc_poles.push_back(cl_poles[i]);
    for (size_t i = 0; i < cl_zeros.size(); ++i) if (!z_canc[i]) unc_zeros.push_back(cl_zeros[i]);

    if (unc_poles.empty()) {
        r.status = SecondOrderValidity::Invalid;
        r.badge_text = "2nd-Ord N/A (All Canceled)";
        r.summary_text = "ℹ 2nd-Order N/A: All closed-loop poles are canceled by zeros (static gain response).";
        return r;
    }

    // 3. Identify slowest uncanceled pole(s)
    double max_re = unc_poles[0].real();
    for (const auto& p : unc_poles) max_re = std::max(max_re, p.real());
    double re_tol = 1e-3 * std::max(1.0, std::abs(max_re));

    int dom_pos = -1, dom_neg = -1;
    double best_imag = -1.0;
    for (size_t i = 0; i < unc_poles.size(); ++i) {
        if (std::abs(unc_poles[i].real() - max_re) <= re_tol && unc_poles[i].imag() > 1e-4) {
            if (unc_poles[i].imag() > best_imag) {
                best_imag = unc_poles[i].imag();
                dom_pos = static_cast<int>(i);
            }
        }
    }
    if (dom_pos >= 0) {
        Complex target_conj = std::conj(unc_poles[static_cast<size_t>(dom_pos)]);
        double best_cd = 1e30;
        for (size_t i = 0; i < unc_poles.size(); ++i) {
            if (static_cast<int>(i) == dom_pos) continue;
            double d = std::abs(unc_poles[i] - target_conj);
            if (d < best_cd) { best_cd = d; dom_neg = static_cast<int>(i); }
        }
    }

    // Check for critically damped repeated real pair at max_re if not complex
    if (dom_pos < 0 || dom_neg < 0) {
        std::vector<int> real_at_max;
        for (size_t i = 0; i < unc_poles.size(); ++i) {
            if (std::abs(unc_poles[i].imag()) <= 1e-4 &&
                std::abs(unc_poles[i].real() - max_re) <= 1e-2 * std::max(1.0, std::abs(max_re))) {
                real_at_max.push_back(static_cast<int>(i));
            }
        }
        if (real_at_max.size() >= 2) {
            dom_pos = real_at_max[0];
            dom_neg = real_at_max[1];
        } else {
            r.status = SecondOrderValidity::Invalid;
            r.badge_text = "✖ Real-Pole Dominated (ζ ≥ 1)";
            if (unc_poles.size() == 1 && unc_zeros.empty()) {
                r.summary_text = QString("ℹ 1st-Order Dominant: Single uncanceled real pole s = %1 (monotonic, 0% OS — underdamped 2nd-order formulas N/A).")
                    .arg(QString::fromStdString(PRECISION.fmt(max_re)));
            } else {
                r.summary_text = QString("✖ Underdamped 2nd-Order Invalid: Slow real pole s = %1 dominates transient (overdamped tail, ζ ≥ 1).")
                    .arg(QString::fromStdString(PRECISION.fmt(max_re)));
            }
            return r;
        }
    }

    r.has_dom_pair = true;
    Complex p_dom = unc_poles[static_cast<size_t>(dom_pos)];
    r.dom_pole = {p_dom.real(), std::abs(p_dom.imag())};
    r.sigma_d = -r.dom_pole.real();
    r.omega_d = r.dom_pole.imag();
    r.omega_n = std::abs(r.dom_pole);
    r.zeta = (r.omega_n > 1e-12) ? std::clamp(r.sigma_d / r.omega_n, 0.0, 1.0) : 1.0;

    // 4. Check uncanceled zeros and remaining uncanceled poles against -5*sigma_d
    for (const auto& z : unc_zeros) {
        if (z.real() >= -1e-6) {
            r.status = SecondOrderValidity::Invalid;
            r.has_violator = true;
            r.violator_pt = z;
            r.min_ratio = -z.real() / std::max(r.sigma_d, 1e-9);
            r.badge_text = "✖ Invalid (RHP Zero)";
            r.summary_text = QString("✖ 2nd-Order Invalid: Uncanceled RHP/jω zero z = %1 causes non-minimum-phase undershoot.")
                .arg(QString::fromStdString(PRECISION.fmtComplex(z)));
            return r;
        }
    }

    double min_p_ratio = std::numeric_limits<double>::infinity();
    Complex worst_p = {0.0, 0.0};
    for (size_t i = 0; i < unc_poles.size(); ++i) {
        if (static_cast<int>(i) == dom_pos || static_cast<int>(i) == dom_neg) continue;
        double ratio = -unc_poles[i].real() / std::max(r.sigma_d, 1e-9);
        if (ratio < min_p_ratio) { min_p_ratio = ratio; worst_p = unc_poles[i]; }
    }

    double min_z_ratio = std::numeric_limits<double>::infinity();
    Complex worst_z = {0.0, 0.0};
    for (const auto& z : unc_zeros) {
        double ratio = -z.real() / std::max(r.sigma_d, 1e-9);
        if (ratio < min_z_ratio) { min_z_ratio = ratio; worst_z = z; }
    }

    r.min_ratio = std::min(min_p_ratio, min_z_ratio);
    bool lim_is_zero = (min_z_ratio <= min_p_ratio);
    Complex lim_pt = lim_is_zero ? worst_z : worst_p;

    size_t dip_cnt = r.dipoles.size();
    QString dip_note = (dip_cnt == 0) ? "" : QString(" [%1 dipole%2 canceled]").arg(dip_cnt).arg(dip_cnt > 1 ? "s" : "");
    QString dom_str = QString("%1 ± j%2 (ζ=%3, ωn=%4)")
        .arg(QString::fromStdString(PRECISION.fmt(r.dom_pole.real())))
        .arg(QString::fromStdString(PRECISION.fmt(r.omega_d)))
        .arg(QString::fromStdString(PRECISION.fmt(r.zeta)))
        .arg(QString::fromStdString(PRECISION.fmt(r.omega_n)));
    double est_os = niseOsFromZeta(r.zeta);
    double est_ts = (r.sigma_d > 1e-9) ? (4.0 / r.sigma_d) : std::numeric_limits<double>::infinity();
    QString est_tp_s = (r.omega_d > 1e-6) ? (QString::fromStdString(PRECISION.fmt(PI / r.omega_d)) + "s") : "∞";
    QString est_str = QString(" | 2nd-Ord Est: %OS=%1%, Ts=%2s, Tp=%3")
        .arg(QString::fromStdString(PRECISION.fmt(est_os)))
        .arg(QString::fromStdString(PRECISION.fmt(est_ts)))
        .arg(est_tp_s);

    if (!std::isfinite(r.min_ratio)) {
        r.status = SecondOrderValidity::Valid;
        r.badge_text = dip_cnt ? "✔ 2nd-Ord Valid (Dipole Canceled)" : "✔ Exact 2nd-Order";
        r.summary_text = QString("✔ 2nd-Order Valid: Dominant %1%2%3.")
            .arg(dom_str, est_str, dip_note);
    } else if (r.min_ratio >= 5.0) {
        r.status = SecondOrderValidity::Valid;
        r.badge_text = QString("✔ 2nd-Ord Valid (%1× ≥ 5×)").arg(QString::fromStdString(PRECISION.fmt(r.min_ratio)));
        r.summary_text = QString("✔ 2nd-Order Valid: s_dom = %1 | Nearest %2 (%3) is %4× σd (≥ 5×)%5%6.")
            .arg(dom_str)
            .arg(lim_is_zero ? "CL zero" : "3rd pole")
            .arg(QString::fromStdString(PRECISION.fmtComplex(lim_pt)))
            .arg(QString::fromStdString(PRECISION.fmt(r.min_ratio)))
            .arg(est_str, dip_note);
    } else if (r.min_ratio >= 3.0) {
        r.status = SecondOrderValidity::Marginal;
        r.has_violator = true;
        r.violator_pt = lim_pt;
        r.badge_text = QString("⚠ Marginal (%1× σd)").arg(QString::fromStdString(PRECISION.fmt(r.min_ratio)));
        r.summary_text = QString("⚠ 2nd-Order Marginal (3×–5×): s_dom = %1 | %2 (%3) is %4× σd (%5)%6%7.")
            .arg(dom_str)
            .arg(lim_is_zero ? "Uncanceled CL zero" : "Non-dominant pole")
            .arg(QString::fromStdString(PRECISION.fmtComplex(lim_pt)))
            .arg(QString::fromStdString(PRECISION.fmt(r.min_ratio)))
            .arg(lim_is_zero ? "moderately raises %OS" : "slightly slows Tr & Ts")
            .arg(est_str, dip_note);
    } else {
        r.status = SecondOrderValidity::Invalid;
        r.has_violator = true;
        r.violator_pt = lim_pt;
        r.badge_text = QString("✖ Invalid (%1× < 5×)").arg(QString::fromStdString(PRECISION.fmt(r.min_ratio)));
        r.summary_text = QString("✖ 2nd-Order Invalid: s_dom = %1 | %2 (%3) is only %4× σd < 5× (%5)%6%7.")
            .arg(dom_str)
            .arg(lim_is_zero ? "Uncanceled CL zero" : "Slow extra pole")
            .arg(QString::fromStdString(PRECISION.fmtComplex(lim_pt)))
            .arg(QString::fromStdString(PRECISION.fmt(r.min_ratio)))
            .arg(lim_is_zero ? "strongly inflates %OS" : "distorts 2nd-order transient")
            .arg(est_str, dip_note);
    }
    return r;
}

class ComplexPlaneCanvas : public QWidget {
    Q_OBJECT
public:
    bool is_z_plane = false;
    bool show_locus = true;
    bool show_ghost_locus = false;
    std::vector<Complex> ghost_poles;
    std::vector<Complex> ghost_zeros;
    std::vector<Complex> cached_ghost_poles;
    std::vector<Complex> cached_ghost_zeros;
    std::vector<std::vector<Complex>> cached_ghost_branches;
    double ghost_loop_gain_factor = 1.0;
    double cached_ghost_loop_sign = 1.0;
    bool show_asymp = true;
    bool has_asymp_centroid = false;
    Complex asymp_centroid = {0.0, 0.0};
    QString asymp_info_str;
    bool show_unit_circle = false;
    bool show_zgrid = false;

    std::vector<Complex> poles;
    std::vector<Complex> zeros;
    std::vector<Complex> cached_poles;
    std::vector<Complex> cached_zeros;
    double cached_loop_sign = 1.0;
    std::vector<Complex> comp_poles;
    std::vector<Complex> comp_zeros;
    std::vector<std::vector<Complex>> cached_branches;
    Complex test_point = {-2.0, 2.0};
    bool is_on_rl = true;
    bool polar_display_mode = false;
    double loop_gain_factor = 1.0;

    // s-Plane Design Spec Overlays (Ts, Tp, zeta) & Intersections
    bool show_ts_line = false;
    double spec_ts = 2.0;
    bool show_tp_line = false;
    double spec_tp = 1.0;
    bool show_zeta_line = false;
    double spec_zeta = 0.7071;

    struct SpecIntersection {
        Complex pt;
        double gain_k;
        double wn;
        QString spec_tag;
        QColor color;
    };
    std::vector<SpecIntersection> current_intersections;

    // Live Gain K Closed-Loop Pole & Zero Tracker
    bool show_live_k_poles = false;
    double live_k_val = 1.0;
    std::vector<Complex> live_cl_poles;
    std::vector<Complex> live_cl_zeros;
    bool show_2nd_order_check = false;
    SecondOrderApproxReport second_order_report;

    // Breakaway / Break-In & jw-Axis Crossing Overlays
    bool show_breakaway = true;
    bool show_jw_crossings = true;
    bool show_dep_arr_angles = true;
    bool show_test_point = true;

    QString param_sym = "K";

    struct DepArrInfo {
        Complex pt;
        double angle_deg;
        bool is_departure; // true = Pole Departure, false = Zero Arrival
    };

    struct CriticalLocusPoint {
        Complex pt;
        double gain_k;
        double wn;
        QString label_tag; // "Brk-Out", "Brk-In", or "jω"
        QColor color;
    };
    std::vector<CriticalLocusPoint> critical_points;

    std::function<void(Complex)> onPointSelected;

    explicit ComplexPlaneCanvas(bool z_mode = false, QWidget* parent = nullptr)
        : QWidget(parent), is_z_plane(z_mode), show_unit_circle(z_mode), show_zgrid(z_mode)
    {
        setMinimumSize(260, 260);
        setCursor(Qt::CrossCursor);
        setFocusPolicy(Qt::ClickFocus);
        setMouseTracking(true);
        grabGesture(Qt::PinchGesture);
        resetView();
    }

    void resetView() {
        user_bounds_set = false;
        update();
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

    void zoomAt(double factor, QPointF anchor_px) {
        if (!user_bounds_set) computeAutoBounds();
        enforceAspectRatio();
        user_bounds_set = true;

        Complex anchor = pxToComplex(anchor_px);
        min_r = anchor.real() - (anchor.real() - min_r) * factor;
        max_r = anchor.real() + (max_r - anchor.real()) * factor;
        min_i = anchor.imag() - (anchor.imag() - min_i) * factor;
        max_i = anchor.imag() + (max_i - anchor.imag()) * factor;
        update();
    }

    void zoomKeyboard(bool zoom_in) {
        zoomAt(zoom_in ? 0.82 : 1.22, currentZoomAnchor());
    }

    void panByFraction(double frac_r, double frac_i) {
        if (!user_bounds_set) computeAutoBounds();
        enforceAspectRatio();
        user_bounds_set = true;
        double dr = (max_r - min_r) * frac_r;
        double di = (max_i - min_i) * frac_i;
        min_r += dr; max_r += dr;
        min_i += di; max_i += di;
        update();
    }

protected:
    bool user_bounds_set = false;
    double min_r = -5.0, max_r = 1.0, min_i = -3.0, max_i = 3.0;
    QPoint pan_start_px;
    bool panning = false;
    bool has_cursor_pos = false;
    QPointF last_cursor_px;

    void enterEvent(QEnterEvent* e) override {
        last_cursor_px = e->position();
        has_cursor_pos = true;
        QWidget::enterEvent(e);
    }

    void leaveEvent(QEvent* e) override {
        has_cursor_pos = false;
        QWidget::leaveEvent(e);
    }

    void computeAutoBounds() {
        std::vector<Complex> pts = poles;
        pts.insert(pts.end(), zeros.begin(), zeros.end());

        if (show_live_k_poles) {
            pts.insert(pts.end(), live_cl_poles.begin(), live_cl_poles.end());
            pts.insert(pts.end(), live_cl_zeros.begin(), live_cl_zeros.end());
        }

        if (show_ghost_locus) {
            pts.insert(pts.end(), ghost_poles.begin(), ghost_poles.end());
            pts.insert(pts.end(), ghost_zeros.begin(), ghost_zeros.end());
        }

        pts.push_back(test_point);
        if (is_z_plane) {
            pts.push_back({1.0, 0.0}); pts.push_back({-1.0, 0.0});
            pts.push_back({0.0, 1.0}); pts.push_back({0.0, -1.0});
        } else {
            pts.push_back({0.0, 0.0});
        }
        double r0 = pts[0].real(), r1 = pts[0].real(), i0 = pts[0].imag(), i1 = pts[0].imag();
        for (const auto& p : pts) {
            r0 = std::min(r0, p.real()); r1 = std::max(r1, p.real());
            i0 = std::min(i0, p.imag()); i1 = std::max(i1, p.imag());
        }
        double span = std::max({r1 - r0, i1 - i0, 2.4}) * 0.68;
        double mr = 0.5 * (r0 + r1), mi = 0.5 * (i0 + i1);
        min_r = mr - span; max_r = mr + span;
        min_i = mi - span; max_i = mi + span;
    }

    void enforceAspectRatio() {
        double pad = 24.0;
        if (width() < 60 || height() < 60) return; // Ignore transient layout passes
        double ew = std::max(40.0, width() - 2.0 * pad);
        double eh = std::max(40.0, height() - 2.0 * pad);
        double span_r = std::max(1e-6, max_r - min_r);
        double span_i = std::max(1e-6, max_i - min_i);
        double mid_r = 0.5 * (min_r + max_r);
        double mid_i = 0.5 * (min_i + max_i);

        if (!user_bounds_set) {
            // Auto-bounds mode: fit all poles, zeros, and test point inside both axes
            double units_per_px = std::max(span_r / ew, span_i / eh);
            min_r = mid_r - 0.5 * units_per_px * ew;
            max_r = mid_r + 0.5 * units_per_px * ew;
            min_i = mid_i - 0.5 * units_per_px * eh;
            max_i = mid_i + 0.5 * units_per_px * eh;
        } else {
            // User-panned/zoomed mode: anchor scale to vertical world span so dragging
            // the horizontal splitter NEVER ratchets the zoom outward!
            double units_per_px = span_i / eh;
            min_r = mid_r - 0.5 * units_per_px * ew;
            max_r = mid_r + 0.5 * units_per_px * ew;
        }
    }

    QPointF toPx(Complex c) const {
        double pad = 24.0;
        double ew = std::max(1.0, width() - 2.0 * pad);
        double eh = std::max(1.0, height() - 2.0 * pad);
        double x = (c.real() - min_r) / (max_r - min_r) * ew + pad;
        double y = (max_i - c.imag()) / (max_i - min_i) * eh + pad;
        return QPointF(x, y);
    }

    Complex pxToComplex(QPointF px) const {
        double pad = 24.0;
        double ew = std::max(1.0, width() - 2.0 * pad);
        double eh = std::max(1.0, height() - 2.0 * pad);
        double re = min_r + (px.x() - pad) / ew * (max_r - min_r);
        double im = max_i - (px.y() - pad) / eh * (max_i - min_i);
        return Complex(re, im);
    }

    bool clipLineToScreen(QPointF& p1, QPointF& p2, double margin = 40.0) const {
        double xmin = -margin, xmax = width() + margin;
        double ymin = -margin, ymax = height() + margin;
        double dx = p2.x() - p1.x(), dy = p2.y() - p1.y();
        double t0 = 0.0, t1 = 1.0;

        auto clipEdge = [&](double p, double q) -> bool {
            if (std::abs(p) < 1e-12) return q >= 0.0;
            double r = q / p;
            if (p < 0.0) {
                if (r > t1) return false;
                if (r > t0) t0 = r;
            } else {
                if (r < t0) return false;
                if (r < t1) t1 = r;
            }
            return true;
        };

        if (!clipEdge(-dx, p1.x() - xmin) || !clipEdge(dx, xmax - p1.x()) ||
            !clipEdge(-dy, p1.y() - ymin) || !clipEdge(dy, ymax - p1.y())) {
            return false;
        }
        QPointF c1(p1.x() + t0 * dx, p1.y() + t0 * dy);
        QPointF c2(p1.x() + t1 * dx, p1.y() + t1 * dy);
        p1 = c1;
        p2 = c2;
        return true;
    }

    void drawClippedLine(QPainter& p, QPointF a, QPointF b) const {
        if (clipLineToScreen(a, b)) p.drawLine(a, b);
    }

    // World-space radius guaranteed to reach past all 4 corners of the current zoomed view
    double farViewRadiusFrom(Complex origin) const {
        double d1 = std::hypot(min_r - origin.real(), min_i - origin.imag());
        double d2 = std::hypot(min_r - origin.real(), max_i - origin.imag());
        double d3 = std::hypot(max_r - origin.real(), min_i - origin.imag());
        double d4 = std::hypot(max_r - origin.real(), max_i - origin.imag());
        return std::max({d1, d2, d3, d4, 1.0}) * 1.5;
    }

    static void drawDirectionArrow(QPainter& p, QPointF p1, QPointF p2) {
        double dx = p2.x() - p1.x();
        double dy = p2.y() - p1.y();
        double len = std::hypot(dx, dy);
        if (len < 1e-3) return;
        double ux = dx / len, uy = dy / len;
        double px = -uy, py = ux;
        double mx = 0.5 * (p1.x() + p2.x()), my = 0.5 * (p1.y() + p2.y());
        double alen = 9.0, aw = 4.4;
        QPointF tip(mx + ux * (alen * 0.45), my + uy * (alen * 0.45));
        QPointF base(tip.x() - ux * alen, tip.y() - uy * alen);

        QPolygonF poly;
        poly << tip
             << QPointF(base.x() + px * aw, base.y() + py * aw)
             << QPointF(base.x() + ux * 2.2, base.y() + uy * 2.2)
             << QPointF(base.x() - px * aw, base.y() - py * aw);
        p.setPen(QPen(QColor(Theme::BG_PLOT), 0.8));
        p.setBrush(QColor(Theme::ACCENT_ARROW));
        p.drawPolygon(poly);
    }

    void paintEvent(QPaintEvent*) override {
        if (!user_bounds_set) computeAutoBounds();
        enforceAspectRatio();

        QPainter p(this);
        QColor badge_bg(Theme::BG_PANEL);
        badge_bg.setAlpha(235);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(rect(), QColor(Theme::BG_PLOT));

        double pz_scale = 1.0;
        for (const auto& pt : poles) pz_scale = std::max(pz_scale, std::abs(pt));
        for (const auto& zt : zeros) pz_scale = std::max(pz_scale, std::abs(zt));
        double max_world_jump = pz_scale * 3.5 + 4.0; // Zoom-independent

        // Grid & Tick Labels (1:1 Square Grid)
        double span = std::min(max_r - min_r, max_i - min_i);
        double raw_step = std::max(span / 6.0, 1e-5);
        double mag = std::pow(10.0, std::floor(std::log10(raw_step)));
        double frac = raw_step / mag;
        double step = (frac < 1.5) ? (1.0 * mag) : ((frac < 3.5) ? (2.0 * mag) : ((frac < 7.5) ? (5.0 * mag) : (10.0 * mag)));

        QPointF orig = toPx({0.0, 0.0});
        p.setFont(QFont("Monospace", 8));

        for (double rv = std::floor(min_r / step) * step; rv <= max_r; rv += step) {
            if (std::abs(rv) < 1e-9) rv = 0.0;
            double x = toPx({rv, 0.0}).x();
            p.setPen(QPen(QColor(Theme::GRID_MAJOR), 1.0));
            p.drawLine(QPointF(x, 0), QPointF(x, height()));
            if (std::abs(rv) > 1e-9 && x > 28 && x < width() - 28) {
                p.setPen(QColor(Theme::TEXT_SECONDARY));
                double lbl_y = std::clamp(orig.y() + 14.0, 14.0, height() - 6.0);
                p.drawText(QRectF(x - 24, lbl_y - 10, 48, 16), Qt::AlignCenter, QString::number(rv, 'g', 4));
            }
        }
        for (double iv = std::floor(min_i / step) * step; iv <= max_i; iv += step) {
            if (std::abs(iv) < 1e-9) iv = 0.0;
            double y = toPx({0.0, iv}).y();
            p.setPen(QPen(QColor(Theme::GRID_MAJOR), 1.0));
            p.drawLine(QPointF(0, y), QPointF(width(), y));
            if (std::abs(iv) > 1e-9 && y > 18 && y < height() - 18) {
                p.setPen(QColor(Theme::TEXT_SECONDARY));
                double lbl_x = std::clamp(orig.x() + 6.0, 6.0, width() - 48.0);
                p.drawText(QRectF(lbl_x, y - 8, 48, 16), Qt::AlignLeft | Qt::AlignVCenter, QString::number(iv, 'g', 4) + "j");
            }
        }

        // Axes
        p.setPen(QPen(QColor(Theme::AXIS_LINE), 1.5));
        p.drawLine(QPointF(0, orig.y()), QPointF(width(), orig.y()));
        p.drawLine(QPointF(orig.x(), 0), QPointF(orig.x(), height()));

        // Constant-zeta spirals on z-plane
        if (is_z_plane && show_zgrid) {
            p.setPen(QPen(QColor("#1e3a4c"), 1.0, Qt::DotLine));
            p.setBrush(Qt::NoBrush);
            for (double zg : {0.2, 0.4, 0.6, 0.8}) {
                double factor = zg / std::sqrt(std::max(1e-6, 1.0 - zg * zg));
                QPainterPath up_path, dn_path;
                for (int k = 0; k <= 80; ++k) {
                    double th = PI * double(k) / 80.0;
                    double r_sp = std::exp(-factor * th);
                    Complex zu = std::polar(r_sp, th * std::sqrt(1.0 - zg * zg));
                    QPointF pu = toPx(zu);
                    QPointF pd = toPx(std::conj(zu));
                    if (k == 0) { up_path.moveTo(pu); dn_path.moveTo(pd); }
                    else { up_path.lineTo(pu); dn_path.lineTo(pd); }
                }
                p.drawPath(up_path);
                p.drawPath(dn_path);
            }
        }

        // Unit Circle for z-Plane
        if (show_unit_circle) {
            QPointF p_tl = toPx({-1.0, 1.0});
            QPointF p_br = toPx({1.0, -1.0});
            p.setPen(QPen(QColor(Theme::ACCENT_ASYMP), 1.8, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(QRectF(p_tl, p_br));
            p.setFont(QFont("Monospace", 8));
            p.drawText(toPx({1.0, 0.0}) + QPointF(6, 12), "z=1 (DC)");
            p.drawText(toPx({-1.0, 0.0}) + QPointF(-52, 12), "z=-1 (Nyq)");
        }

        // Asymptotes
        has_asymp_centroid = false;
        asymp_info_str.clear();
        if (show_asymp && poles.size() != zeros.size()) {
            int diff = static_cast<int>(poles.size()) - static_cast<int>(zeros.size());
            double sum_p = 0.0, sum_z = 0.0;
            for (const auto& pt : poles) sum_p += pt.real();
            for (const auto& zt : zeros) sum_z += zt.real();
            double sigma_a = (sum_p - sum_z) / double(diff);
            if (std::abs(sigma_a) < 1e-12) sigma_a = 0.0;

            if (std::abs(diff) >= 2) {
                has_asymp_centroid = true;
                asymp_centroid = {sigma_a, 0.0};
            }

            QPointF c_px = toPx({sigma_a, 0.0});
            double rad = farViewRadiusFrom({sigma_a, 0.0});
            p.setPen(QPen(QColor(Theme::ACCENT_ASYMP), 1.3, Qt::DashLine));
            bool comp_locus = (loop_gain_factor < 0.0);
            QStringList ang_list;
            for (int k = 0; k < std::abs(diff); ++k) {
                double ang = (comp_locus ? (2.0 * k * PI) : ((2.0 * k + 1.0) * PI)) / std::abs(diff);
                QPointF far_px = toPx({sigma_a + rad * std::cos(ang), rad * std::sin(ang)});
                drawClippedLine(p, c_px, far_px);
                ang_list << (QString::fromStdString(PRECISION.fmt(ang * 180.0 / PI, false, true)) + "°");
            }
            if (!is_z_plane) {
                asymp_info_str = (std::abs(diff) >= 2)
                    ? QString("Asymptotes (n−m=%1): σa = %2  |  θa = %3")
                        .arg(diff)
                        .arg(QString::fromStdString(PRECISION.fmt(sigma_a)))
                        .arg(ang_list.join(", "))
                    : QString("Asymptote (n−m=%1): θa = %2 (Real axis)").arg(diff).arg(ang_list.join(", "));
            }
        }

        // Uncompensated "Ghost" Root Locus Overlay (Dashed Reference Curve + Faint Poles/Zeros)
        if (show_ghost_locus && !ghost_poles.empty()) {
            double ghost_sign = (ghost_loop_gain_factor < 0.0) ? -1.0 : 1.0;
            if (ghost_poles != cached_ghost_poles || ghost_zeros != cached_ghost_zeros || ghost_sign != cached_ghost_loop_sign) {
                cached_ghost_poles = ghost_poles;
                cached_ghost_zeros = ghost_zeros;
                cached_ghost_loop_sign = ghost_sign;
                cached_ghost_branches = computeRootLocusBranches(ghost_poles, ghost_zeros, 400, ghost_sign);
            }
            QColor ghost_col(148, 163, 184, 120);
            QPen ghost_pen(ghost_col, 1.8);
            // Values are multiples of pen width (1.8px): {dash_len, gap_len}
            // Increase the second number for wider spacing (e.g. {4.0, 5.0} or {5.0, 7.0})
            ghost_pen.setDashPattern({4.5, 5.5});
            p.setPen(ghost_pen);
            p.setBrush(Qt::NoBrush);

            for (const auto& br : cached_ghost_branches) {
                QPainterPath gpath;
                bool has_prev = false;
                QPointF last_pt;

                for (size_t i = 0; i + 1 < br.size(); ++i) {
                    double local_rad = std::max(std::abs(br[i]), std::abs(br[i + 1]));
                    double allowed_jump = std::max(max_world_jump, local_rad * 0.45);
                    if (std::abs(br[i + 1] - br[i]) > allowed_jump) {
                        has_prev = false;
                        continue;
                    }

                    QPointF a = toPx(br[i]);
                    QPointF b = toPx(br[i + 1]);
                    if (clipLineToScreen(a, b, 24.0)) {
                        if (!has_prev || std::hypot(a.x() - last_pt.x(), a.y() - last_pt.y()) > 1.0) {
                            gpath.moveTo(a);
                        }
                        gpath.lineTo(b);
                        last_pt = b;
                        has_prev = true;
                    } else {
                        has_prev = false;
                    }
                }
                p.drawPath(gpath);
            }

            // Faint Ghost Open-Loop Poles (×) and Zeros (○)
            p.setPen(QPen(QColor(255, 95, 86, 110), 1.6));
            for (const auto& gp : ghost_poles) {
                QPointF gpx = toPx(gp);
                p.drawLine(gpx + QPointF(-4.5, -4.5), gpx + QPointF(4.5, 4.5));
                p.drawLine(gpx + QPointF(-4.5,  4.5), gpx + QPointF(4.5, -4.5));
            }
            p.setPen(QPen(QColor(56, 189, 248, 110), 1.6));
            for (const auto& gz : ghost_zeros) {
                p.drawEllipse(toPx(gz), 4.5, 4.5);
            }
        }

        // Root Locus Branches + Directional Arrows (➤)
        if (show_locus) {
            // Update cached Root Locus branches whenever poles or zeros change
            double cur_loop_sign = (loop_gain_factor < 0.0) ? -1.0 : 1.0;
            if (poles != cached_poles || zeros != cached_zeros || cur_loop_sign != cached_loop_sign) {
                cached_poles = poles;
                cached_zeros = zeros;
                cached_loop_sign = cur_loop_sign;
                cached_branches = (poles.empty() && zeros.empty())
                    ? std::vector<std::vector<Complex>>{}
                    : computeRootLocusBranches(poles, zeros, 400, cur_loop_sign);
            }

            // Root Locus Branches + Directional Arrows (➤)
            if (show_locus && !cached_branches.empty()) {
                double pz_scale = 1.0;
                for (const auto& pt : poles) pz_scale = std::max(pz_scale, std::abs(pt));
                for (const auto& zt : zeros) pz_scale = std::max(pz_scale, std::abs(zt));
                // World-space discontinuity threshold (zoom-independent)
                double max_world_jump = std::max(pz_scale * 8.0, 25.0);

                p.setPen(QPen(QColor(Theme::ACCENT_LOCUS), 2.2));
                p.setBrush(Qt::NoBrush);

                for (const auto& br : cached_branches) {
                    if (br.size() < 2) continue;
                    double accum_px = 0.0, next_arrow_at = 42.0;
                    const double arrow_spacing = 85.0;
                    std::vector<std::pair<QPointF, QPointF>> arrows;

                    for (size_t i = 0; i + 1 < br.size(); ++i) {
                        // Scale allowed step with distance from origin so far-field asymptotic steps never break
                        double local_rad = std::max( std::abs(br[i]), std::abs(br[i + 1]) );
                        double allowed_jump = std::max(max_world_jump, local_rad * 0.45);
                        if (std::abs(br[i + 1] - br[i]) > allowed_jump) {
                            accum_px = 0.0;
                            next_arrow_at = 42.0;
                            continue;
                        }

                        QPointF seg_a = toPx(br[i]);
                        QPointF seg_b = toPx(br[i + 1]);
                        if (clipLineToScreen(seg_a, seg_b, 24.0)) {
                            p.drawLine(seg_a, seg_b);

                            double dx = seg_b.x() - seg_a.x();
                            double dy = seg_b.y() - seg_a.y();
                            double vis_len = std::hypot(dx, dy);
                            if (vis_len > 0.5) {
                                double ux = dx / vis_len;
                                double uy = dy / vis_len;
                                while (accum_px + vis_len >= next_arrow_at) {
                                    double d_along = next_arrow_at - accum_px;
                                    QPointF mid_pt(seg_a.x() + ux * d_along, seg_a.y() + uy * d_along);
                                    arrows.push_back({mid_pt - QPointF(ux * 5.0, uy * 5.0),
                                                    mid_pt + QPointF(ux * 5.0, uy * 5.0)});
                                    next_arrow_at += arrow_spacing;
                                }
                                accum_px += vis_len;
                            }
                        } else {
                            // Reset arrow spacing when branch exits and re-enters the viewport
                            accum_px = 0.0;
                            next_arrow_at = 42.0;
                        }
                    }

                    for (const auto& [a1, a2] : arrows) drawDirectionArrow(p, a1, a2);
                    // Restore locus pen for the next branch after drawDirectionArrow changes pen/brush
                    p.setPen(QPen(QColor(Theme::ACCENT_LOCUS), 2.2));
                    p.setBrush(Qt::NoBrush);
                }
            }
        }

        // =====================================================================
        // s-Plane Spec Lines (Ts, Tp, zeta), RL Intersections & Live K Poles
        // =====================================================================
        current_intersections.clear();
        if (!is_z_plane) {
            double cur_loop_sign = (loop_gain_factor < 0.0) ? -1.0 : 1.0;
            if (poles != cached_poles || zeros != cached_zeros || cur_loop_sign != cached_loop_sign) {
                cached_poles = poles;
                cached_zeros = zeros;
                cached_loop_sign = cur_loop_sign;
                cached_branches = (poles.empty() && zeros.empty())
                    ? std::vector<std::vector<Complex>>{}
                    : computeRootLocusBranches(poles, zeros, 400, cur_loop_sign);
            }
            const auto& branches = cached_branches;

            auto addCrossing = [&](Complex p1, Complex p2, double t_frac, const QString& tag, const QColor& col) {
                Complex x_pt = p1 + t_frac * (p2 - p1);
                // Avoid duplicate markers if branches overlap or touch real axis
                for (const auto& ex : current_intersections) {
                    if (std::abs(ex.pt - x_pt) < 1e-2 * span && ex.spec_tag == tag) return;
                }
                auto ev = evaluateTransferFunction(poles, zeros, x_pt, loop_gain_factor);
                current_intersections.push_back({x_pt, ev.rl_gain_k, std::abs(x_pt), tag, col});
            };

            // 1. Settling Time Ts Line: Re(s) = -4 / Ts
            if (show_ts_line && spec_ts > 1e-4) {
                double sigma_target = -4.0 / spec_ts;
                double x_px = toPx({sigma_target, 0.0}).x();
                QColor ts_col("#38bdf8"); // Sky Blue
                p.setPen(QPen(ts_col, 1.5, Qt::DashLine));
                p.drawLine(QPointF(x_px, 0), QPointF(x_px, height()));
                p.setFont(QFont("Monospace", 8, QFont::Bold));
                p.drawText(QPointF(x_px + 5, 18), QString("Ts=%1s (σ=%2)")
                    .arg(QString::fromStdString(PRECISION.fmt(spec_ts)))
                    .arg(QString::fromStdString(PRECISION.fmt(sigma_target))));

                for (const auto& br : branches) {
                    for (size_t i = 0; i + 1 < br.size(); ++i) {
                        double f1 = br[i].real() - sigma_target;
                        double f2 = br[i + 1].real() - sigma_target;
                        if ((f1 <= 0.0 && f2 >= 0.0) || (f1 >= 0.0 && f2 <= 0.0)) {
                            double denom = f1 - f2;
                            if (std::abs(denom) > 1e-12) {
                                addCrossing(br[i], br[i + 1], f1 / denom, "Ts", ts_col);
                            }
                        }
                    }
                }
            }

            // 2. Peak Time Tp Lines: Im(s) = ±pi / Tp
            if (show_tp_line && spec_tp > 1e-4) {
                double wd_target = PI / spec_tp;
                QColor tp_col("#f472b6"); // Pink-Magenta
                p.setPen(QPen(tp_col, 1.5, Qt::DashLine));
                double y_pos = toPx({0.0,  wd_target}).y();
                double y_neg = toPx({0.0, -wd_target}).y();
                p.drawLine(QPointF(0, y_pos), QPointF(width(), y_pos));
                p.drawLine(QPointF(0, y_neg), QPointF(width(), y_neg));
                p.setFont(QFont("Monospace", 8, QFont::Bold));
                p.drawText(QPointF(30, y_pos - 5), QString("Tp=%1s (+ωd=%2)")
                    .arg(QString::fromStdString(PRECISION.fmt(spec_tp)))
                    .arg(QString::fromStdString(PRECISION.fmt(wd_target))));

                for (double sign_w : {1.0, -1.0}) {
                    double w_aim = sign_w * wd_target;
                    for (const auto& br : branches) {
                        for (size_t i = 0; i + 1 < br.size(); ++i) {
                            double f1 = br[i].imag() - w_aim;
                            double f2 = br[i + 1].imag() - w_aim;
                            if ((f1 <= 0.0 && f2 >= 0.0) || (f1 >= 0.0 && f2 <= 0.0)) {
                                double denom = f1 - f2;
                                if (std::abs(denom) > 1e-12) {
                                    addCrossing(br[i], br[i + 1], f1 / denom, "Tp", tp_col);
                                }
                            }
                        }
                    }
                }
            }

            // 3. Damping Ratio zeta Rays: s = -r*zeta ± j*r*sqrt(1 - zeta^2)
            if (show_zeta_line && spec_zeta >= 0.0 && spec_zeta <= 1.0) {
                QColor z_col("#facc15"); // Amber-Gold
                double sin_th = std::sqrt(std::max(0.0, 1.0 - spec_zeta * spec_zeta));
                double ray_len = farViewRadiusFrom({0.0, 0.0});
                QPointF p_orig = toPx({0.0, 0.0});
                QPointF p_up   = toPx({-ray_len * spec_zeta,  ray_len * sin_th});
                QPointF p_dn   = toPx({-ray_len * spec_zeta, -ray_len * sin_th});

                p.setPen(QPen(z_col, 1.5, Qt::DashLine));
                QPointF vis_a = p_orig, vis_b = p_up;
                if (clipLineToScreen(vis_a, vis_b, 0.0)) {
                    p.drawLine(vis_a, vis_b);
                    // Pin the ζ label onto the visible portion of the ray even when zoomed in
                    QPointF lbl_pos = 0.65 * vis_a + 0.35 * vis_b;
                    p.setFont(QFont("Monospace", 8, QFont::Bold));
                    p.drawText(lbl_pos + QPointF(6, -6), QString("ζ=%1 (%OS=%2%)")
                        .arg(QString::fromStdString(PRECISION.fmt(spec_zeta)))
                        .arg(QString::fromStdString(PRECISION.fmt(niseOsFromZeta(spec_zeta)))));
                }
                if (sin_th > 1e-6) drawClippedLine(p, p_orig, p_dn);

                // Ray equation in LHP: sin_th * Re(s) + spec_zeta * |Im(s)| = 0
                std::vector<double> signs = (sin_th > 1e-6) ? std::vector<double>{1.0, -1.0}
                                                            : std::vector<double>{1.0};
                for (double sign_im : signs) {
                    for (const auto& br : branches) {
                        for (size_t i = 0; i + 1 < br.size(); ++i) {
                            if (br[i].real() > 1e-4 && br[i + 1].real() > 1e-4) continue;
                            if (sign_im * br[i].imag() < -1e-5 && sign_im * br[i + 1].imag() < -1e-5) continue;
                            double f1 = sin_th * br[i].real() + spec_zeta * (sign_im * br[i].imag());
                            double f2 = sin_th * br[i + 1].real() + spec_zeta * (sign_im * br[i + 1].imag());
                            if ((f1 <= 0.0 && f2 >= 0.0) || (f1 >= 0.0 && f2 <= 0.0)) {
                                double denom = f1 - f2;
                                if (std::abs(denom) > 1e-12) {
                                    double t_f = f1 / denom;
                                    Complex cand = br[i] + t_f * (br[i + 1] - br[i]);
                                    if (cand.real() <= 1e-4 && sign_im * cand.imag() >= -1e-4 && std::abs(cand) > 1e-4) {
                                        addCrossing(br[i], br[i + 1], t_f, "ζ", z_col);
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // 3B. Pairwise Spec-Line Target Intersections (Ts∩Tp, ζ∩Ts, ζ∩Tp) — Clickable to Snap!
            bool valid_ts = (show_ts_line && spec_ts > 1e-4);
            bool valid_tp = (show_tp_line && spec_tp > 1e-4);
            bool valid_z  = (show_zeta_line && spec_zeta >= 0.0 && spec_zeta <= 1.0);

            auto addSpecTarget = [&](Complex spt, const QString& stag, const QColor& col) {
                auto ev_t = evaluateTransferFunction(poles, zeros, spt, loop_gain_factor);
                current_intersections.push_back({spt, ev_t.rl_gain_k, std::abs(spt), stag, col});
            };

            if (valid_ts && valid_tp) {
                double sig = -4.0 / spec_ts;
                double wd  = PI / spec_tp;
                addSpecTarget({sig,  wd}, "Ts∩Tp", QColor("#2dd4bf"));
                addSpecTarget({sig, -wd}, "Ts∩Tp", QColor("#2dd4bf"));
            }
            if (valid_ts && valid_z && spec_zeta > 1e-4) {
                double sig = -4.0 / spec_ts;
                double wd  = (-sig) * std::sqrt(std::max(0.0, 1.0 - spec_zeta * spec_zeta)) / spec_zeta;
                addSpecTarget({sig,  wd}, "ζ∩Ts", QColor("#34d399"));
                if (wd > 1e-6) addSpecTarget({sig, -wd}, "ζ∩Ts", QColor("#34d399"));
            }
            if (valid_tp && valid_z && spec_zeta < 1.0 - 1e-6) {
                double wd  = PI / spec_tp;
                double sig = -wd * spec_zeta / std::sqrt(std::max(1e-12, 1.0 - spec_zeta * spec_zeta));
                addSpecTarget({sig,  wd}, "ζ∩Tp", QColor("#c084fc"));
                addSpecTarget({sig, -wd}, "ζ∩Tp", QColor("#c084fc"));
            }

            // Draw RL Intersection Diamonds (◆) & Spec-Pair Target Bullseyes (⊙) + Callouts
            p.setFont(QFont("Monospace", 8, QFont::Bold));
            for (const auto& ix : current_intersections) {
                QPointF ipx = toPx(ix.pt);
                bool is_spec_pair = ix.spec_tag.contains("∩");

                if (is_spec_pair) {
                    // Concentric bullseye marker (⊙) for spec-line intersections
                    p.setPen(QPen(Qt::white, 1.3));
                    p.setBrush(badge_bg);
                    p.drawEllipse(ipx, 6.8, 6.8);
                    p.setPen(QPen(ix.color, 1.5));
                    p.setBrush(ix.color);
                    p.drawEllipse(ipx, 3.0, 3.0);
                } else {
                    // Diamond marker (◆) for Root Locus crossings
                    QPolygonF dia;
                    dia << (ipx + QPointF(0, -6)) << (ipx + QPointF(6, 0))
                        << (ipx + QPointF(0,  6)) << (ipx + QPointF(-6, 0));
                    p.setPen(QPen(Qt::white, 1.2));
                    p.setBrush(ix.color);
                    p.drawPolygon(dia);
                }

                // Draw compact callout label on upper-half-plane & real axis to prevent conjugate clutter
                if (ix.pt.imag() >= -1e-4) {
                    QString txt;
                    if (is_spec_pair) {
                        auto ev_s = evaluateTransferFunction(poles, zeros, ix.pt, loop_gain_factor);
                        double def_d = computeAngleDeficiency(ev_s.angle_deg);
                        txt = QString("[%1] s=%2 | Δθ=%3°, %4=%5")
                            .arg(ix.spec_tag)
                            .arg(QString::fromStdString(PRECISION.fmtComplex(ix.pt)))
                            .arg(QString::fromStdString(PRECISION.fmt(def_d, true)))
                            .arg(param_sym)
                            .arg(ev_s.at_zero ? "Inf" : QString::fromStdString(PRECISION.fmt(ix.gain_k)));
                    } else {
                        txt = QString("[%1] %2=%3, ωn=%4")
                            .arg(ix.spec_tag)
                            .arg(param_sym)
                            .arg(QString::fromStdString(PRECISION.fmt(ix.gain_k)))
                            .arg(QString::fromStdString(PRECISION.fmt(ix.wn)));
                    }

                    QFontMetrics fm(p.font());
                    int tw = fm.horizontalAdvance(txt) + 10;
                    QColor fg_col = Theme::is_light ? ix.color.darker(135) : ix.color;
                    double y_off = is_spec_pair ? 8.0 : -20.0; // Offset below for bullseye so it doesn't collide with RL diamond!
                    QRectF box(ipx.x() + 8, ipx.y() + y_off, tw, 18);
                    p.setBrush(badge_bg);
                    p.setPen(QPen(fg_col, 1.1));
                    p.drawRoundedRect(box, 3, 3);
                    p.setPen(fg_col);
                    p.drawText(box, Qt::AlignCenter, txt);
                }
            }

            // 5. Real-Axis Breakaway / Break-In Points: N(s)*D'(s) - D(s)*N'(s) = 0
            critical_points.clear();
            if (show_breakaway && !poles.empty()) {
                Poly D = polyFromRoots(poles);
                Poly N = polyFromRoots(zeros);
                Poly dD = polyDeriv(D);
                Poly dN = polyDeriv(N);
                Poly char_brk = polySub(polyMul(N, dD), polyMul(D, dN));
                auto cand_roots = solvePolynomialRoots(char_brk);

                for (const auto& r : cand_roots) {
                    if (std::abs(r.imag()) > 1e-3) continue; // Must be on real axis
                    double sigma = r.real();
                    // Skip if it coincides directly with an open-loop single pole/zero
                    Complex n_val = polyVal(N, Complex(sigma, 0.0));
                    Complex d_val = polyVal(D, Complex(sigma, 0.0));
                    if (std::abs(n_val) < 1e-9) continue;

                    double eff_gain = (std::abs(loop_gain_factor) > 1e-15) ? loop_gain_factor : 1.0;
                    double k_here = -(d_val / n_val).real() / eff_gain;
                    if (k_here <= 1e-6 || !std::isfinite(k_here)) continue;

                    // Verify angle condition at sigma + j0
                    auto ev = evaluateTransferFunction(poles, zeros, Complex(sigma, 0.0), loop_gain_factor);
                    if (!ev.at_pole && std::abs(computeAngleDeficiency(ev.angle_deg)) > 2.0) continue;
                    // Deduplicate nearby roots
                    bool dup = false;
                    for (const auto& cp : critical_points) {
                        if (std::abs(cp.pt.real() - sigma) < 1e-2 * span) { dup = true; break; }
                    }
                    if (dup) continue;

                    // Check second derivative / neighbor K to classify Breakaway vs Break-In
                    double eps = 1e-3 * std::max(1.0, std::abs(sigma));
                    double k_left  = -(polyVal(D, sigma - eps) / polyVal(N, sigma - eps)).real() / eff_gain;
                    double k_right = -(polyVal(D, sigma + eps) / polyVal(N, sigma + eps)).real() / eff_gain;
                    bool is_break_in = (k_here < k_left && k_here < k_right);

                    critical_points.push_back({
                        Complex(sigma, 0.0),
                        k_here,
                        std::abs(sigma),
                        is_break_in ? "Brk-In" : "Brk-Out",
                        QColor("#fb923c") // Coral-Orange
                    });
                }
            }

            // 6. jw-Axis Crossings: Re(s) = 0 along Root Locus branches (with Exact Angle Polishing)
            if (show_jw_crossings) {
                auto polishJwCrossing = [&](double w_init, double w_lo, double w_hi) -> std::pair<bool, double> {
                    // On the Root Locus (K > 0), a point s = j*w is on the locus iff angleDeficiency(j*w) == 0.
                    auto angleErr = [&](double w) -> double {
                        auto ev = evaluateTransferFunction(poles, zeros, Complex(0.0, w), loop_gain_factor);
                        // Signed angle error from ±180 deg in [-180, 180]
                        double err = std::fmod(ev.angle_deg - 180.0, 360.0);
                        if (err <= -180.0) err += 360.0;
                        if (err >   180.0) err -= 360.0;
                        return err;
                    };

                    double w = w_init;
                    for (int it = 0; it < 12; ++it) {
                        double f = angleErr(w);
                        if (std::abs(f) < 1e-9) return {true, w};
                        double eps = std::max(1e-6, std::abs(w) * 1e-5);
                        double df = (angleErr(w + eps) - angleErr(w - eps)) / (2.0 * eps);
                        if (std::abs(df) < 1e-12) break;
                        double w_next = w - f / df;
                        // Keep within reasonable neighborhood of the bracket
                        double pad = std::max(2.0, std::abs(w_hi - w_lo) * 2.0);
                        if (w_next < std::min(w_lo, w_hi) - pad || w_next > std::max(w_lo, w_hi) + pad) break;
                        w = w_next;
                    }
                    return {std::abs(angleErr(w)) < 0.05, w};
                };

                auto addUniqueJw = [&](Complex jw_pt, double k_val) {
                    if (!std::isfinite(k_val) || k_val < -1e-7) return;
                    k_val = std::max(0.0, k_val);
                    for (const auto& cp : critical_points) {
                        if (cp.label_tag == "jω" && std::abs(cp.pt - jw_pt) < 1e-2 * span) return;
                    }
                    critical_points.push_back({
                        jw_pt,
                        k_val,
                        std::abs(jw_pt.imag()),
                        "jω",
                        QColor("#22d3ee") // Bright Cyan
                    });
                };

                // 6A. Open-loop poles starting directly on the jw-axis at K = 0 (excluding origin s = 0)
                for (const auto& p_ol : poles) {
                    if (std::abs(p_ol.real()) < 1e-5 && std::abs(p_ol.imag()) > 1e-4) {
                        addUniqueJw(Complex(0.0, p_ol.imag()), 0.0);
                    }
                }

                // 6B. Exact analytical check for real-axis crossing through the origin (s = 0)
                if (!poles.empty()) {
                    Poly D_ol = polyFromRoots(poles);
                    Poly N_ol = polyFromRoots(zeros);
                    double d0 = D_ol.back().real();
                    double n0 = N_ol.back().real();
                    double eff_gain = (std::abs(loop_gain_factor) > 1e-15) ? loop_gain_factor : 1.0;
                    if (std::abs(n0) > 1e-10 && std::abs(d0) > 1e-10) {
                        double k_orig = -d0 / (n0 * eff_gain);
                        if (k_orig > 1e-6) {
                            addUniqueJw(Complex(0.0, 0.0), k_orig);
                        }
                    }
                }

                // 6C. Branch sign-change detection + exact Newton angle polishing on s = j*w
                for (const auto& br : branches) {
                    for (size_t i = 0; i + 1 < br.size(); ++i) {
                        double r1 = br[i].real();
                        double r2 = br[i + 1].real();
                        if ((r1 < -1e-7 && r2 >= -1e-7) || (r1 > 1e-7 && r2 <= 1e-7)) {
                            double denom = r1 - r2;
                            if (std::abs(denom) < 1e-12) continue;
                            double t_f = r1 / denom;
                            double w1 = br[i].imag(), w2 = br[i + 1].imag();
                            double w_guess = w1 + t_f * (w2 - w1);
                            if (std::abs(w_guess) < 1e-4) continue; // Origin handled by 6B

                            auto [ok, w_exact] = polishJwCrossing(w_guess, w1, w2);
                            double w_final = ok ? w_exact : w_guess;
                            Complex jw_pt(0.0, w_final);
                            auto ev = evaluateTransferFunction(poles, zeros, jw_pt, loop_gain_factor);
                            if (std::isfinite(ev.rl_gain_k) && ev.rl_gain_k > 0.0) {
                                addUniqueJw(jw_pt, ev.rl_gain_k);
                            }
                        }
                    }
                }
            }

            // Draw Breakaway/Break-In & jw-Axis Crossing Markers + Callout Badges
            p.setFont(QFont("Monospace", 8, QFont::Bold));
            for (const auto& cp : critical_points) {
                QPointF cpx = toPx(cp.pt);

                if (cp.label_tag == "jω") {
                    // Draw a target circle on the jw axis
                    p.setPen(QPen(Qt::white, 1.4));
                    p.setBrush(cp.color);
                    p.drawEllipse(cpx, 5.5, 5.5);
                } else {
                    // Draw a rotated square / diamond on the real axis for Breakaway/Break-In
                    QPolygonF dia;
                    dia << (cpx + QPointF(0, -6.5)) << (cpx + QPointF(6.5, 0))
                        << (cpx + QPointF(0,  6.5)) << (cpx + QPointF(-6.5, 0));
                    p.setPen(QPen(Qt::white, 1.4));
                    p.setBrush(cp.color);
                    p.drawPolygon(dia);
                }

                // Draw callout label (for upper-half-plane jw crossings and all real breakaway points)
                if (cp.pt.imag() >= -1e-4) {
                    QString txt = (cp.label_tag == "jω")
                        ? QString("[jω=±%1j] %2=%3, ωn=%1")
                              .arg(QString::fromStdString(PRECISION.fmt(cp.wn)))
                              .arg(param_sym)
                              .arg(QString::fromStdString(PRECISION.fmt(cp.gain_k)))
                        : QString("[%1 s=%2] %3=%4")
                              .arg(cp.label_tag)
                              .arg(QString::fromStdString(PRECISION.fmt(cp.pt.real())))
                              .arg(param_sym)
                              .arg(QString::fromStdString(PRECISION.fmt(cp.gain_k)));

                    QColor fg_col = Theme::is_light ? cp.color.darker(135) : cp.color;
                    QFontMetrics fm(p.font());
                    int tw = fm.horizontalAdvance(txt) + 10;
                    double y_off = (cp.label_tag == "jω") ? -22.0 : 10.0;
                    QRectF box(cpx.x() + 8, cpx.y() + y_off, tw, 18);
                    p.setBrush(badge_bg);
                    p.setPen(QPen(fg_col, 1.1));
                    p.drawRoundedRect(box, 3, 3);
                    p.setPen(fg_col);
                    p.drawText(box, Qt::AlignCenter, txt);
                }
            }

            // Draw Asymptote Real-Axis Intercept (σa) Marker & Callout Badge
            if (has_asymp_centroid) {
                QPointF apx = toPx(asymp_centroid);
                if (rect().adjusted(-30, -30, 30, 30).contains(apx.toPoint())) {
                    QColor acol(Theme::ACCENT_ASYMP);

                    // Target ring + vertical real-axis tick at (σa, 0)
                    p.setPen(QPen(acol, 1.8));
                    p.drawLine(apx + QPointF(0, -7.0), apx + QPointF(0, 7.0));
                    p.setPen(QPen(Qt::white, 1.3));
                    p.setBrush(acol);
                    p.drawEllipse(apx, 4.2, 4.2);

                    p.setFont(QFont("Monospace", 8, QFont::Bold));
                    QString txt = QString("[σa = %1]")
                        .arg(QString::fromStdString(PRECISION.fmt(asymp_centroid.real())));
                    QFontMetrics fm(p.font());
                    int tw = fm.horizontalAdvance(txt) + 10;

                    // Place above the real axis so it never overlaps [Brk-Out]/[Brk-In] below;
                    // nudge higher if an origin [jω] badge is also sitting near (0, 0).
                    double y_off = -25.0;
                    for (const auto& cp : critical_points) {
                        if (cp.label_tag == "jω" && std::abs(cp.pt - asymp_centroid) < 1e-2 * span) {
                            y_off = -45.0;
                            break;
                        }
                    }

                    double bx = std::clamp(apx.x() + 8.0, 6.0, std::max(6.0, double(width() - tw - 6)));
                    QRectF box(bx, apx.y() + y_off, tw, 18);
                    p.setBrush(Theme::is_light ? QColor(255, 255, 255, 235) : QColor(13, 17, 26, 230));
                    p.setPen(QPen(acol, 1.1));
                    p.drawRoundedRect(box, 3, 3);
                    p.setPen(acol);
                    p.drawText(box, Qt::AlignCenter, txt);
                }
            }
        }

        // Vector rays to Test Point
        QPointF tp_px;
        if (show_test_point) {
            tp_px = toPx(test_point);
            p.setPen(QPen(QColor("#1e40af"), 1.1, Qt::DotLine));
            for (const auto& pt : poles) drawClippedLine(p, toPx(pt), tp_px);
            p.setPen(QPen(QColor("#881337"), 1.1, Qt::DotLine));
            for (const auto& zt : zeros) drawClippedLine(p, toPx(zt), tp_px);
        }
        

        // Open-Loop Zeros (○) — ghosted when Vary Gain K is active
        {
            QColor ol_z_col(Theme::ACCENT_ZERO);
            if (show_live_k_poles) {
                ol_z_col.setAlpha(80);
                p.setPen(QPen(ol_z_col, 1.5, Qt::DashLine));
                p.setBrush(Qt::NoBrush);
            } else {
                p.setPen(QPen(ol_z_col, 2.2));
                p.setBrush(QColor(Theme::BG_PLOT));
            }
            for (const auto& zr : zeros) {
                p.drawEllipse(toPx(zr), 5.5, 5.5);
            }
        }

        // Open-Loop Poles (×) — ghosted when Vary Gain K is active
        {
            QColor ol_p_col(Theme::ACCENT_POLE);
            if (show_live_k_poles) ol_p_col.setAlpha(80);
            p.setPen(QPen(ol_p_col, show_live_k_poles ? 1.5 : 2.2));
            double r_p = show_live_k_poles ? 5.0 : 5.5;
            for (const auto& pl : poles) {
                QPointF ppx = toPx(pl);
                p.drawLine(ppx + QPointF(-r_p, -r_p), ppx + QPointF(r_p,  r_p));
                p.drawLine(ppx + QPointF(-r_p,  r_p), ppx + QPointF(r_p, -r_p));
            }
        }

        // Compensator Gc(s) Open-Loop Zeros (○) & Poles (×) — also ghosted when Vary Gain K is active
        if (!comp_zeros.empty() || !comp_poles.empty()) {
            QColor comp_col("#34d399");
            if (show_live_k_poles) comp_col.setAlpha(85);
            p.setPen(QPen(comp_col, show_live_k_poles ? 1.6 : 2.5));
            p.setBrush(show_live_k_poles ? QBrush(Qt::NoBrush) : QBrush(QColor(Theme::BG_PLOT)));
            for (const auto& cz : comp_zeros) {
                p.drawEllipse(toPx(cz), 6.5, 6.5);
            }
            for (const auto& cp : comp_poles) {
                QPointF ppx = toPx(cp);
                p.drawLine(ppx + QPointF(-6.2, -6.2), ppx + QPointF(6.2,  6.2));
                p.drawLine(ppx + QPointF(-6.2,  6.2), ppx + QPointF(6.2, -6.2));
            }
        }

        // Active Closed-Loop Zeros (○) & Closed-Loop Poles (×) when Vary Gain K is enabled
        if (show_live_k_poles) {
            // 1. Closed-Loop Zeros (○)
            QColor cl_z_col(Theme::ACCENT_ZERO);
            p.setPen(QPen(cl_z_col, 2.5));
            p.setBrush(QColor(Theme::BG_PLOT)); // Masks ghosted OL zero / locus line inside the circle
            for (const auto& cz : live_cl_zeros) {
                QPointF zpx = toPx(cz);
                p.drawEllipse(zpx, 6.0, 6.0);
            }

            // 2. Closed-Loop Poles (×) with subtle plot-background halo for contrast on the locus curve
            QColor cl_p_col(Theme::ACCENT_POLE); // Swap to Theme::ACCENT_PID if you prefer green CL × markers
            QColor halo_col(Theme::BG_PLOT);
            halo_col.setAlpha(210);
            p.setBrush(Qt::NoBrush);
            for (const auto& cp : live_cl_poles) {
                QPointF cpx = toPx(cp);
                p.setPen(QPen(halo_col, 4.4, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(cpx + QPointF(-6.0, -6.0), cpx + QPointF(6.0,  6.0));
                p.drawLine(cpx + QPointF(-6.0,  6.0), cpx + QPointF(6.0, -6.0));

                p.setPen(QPen(cl_p_col, 2.6, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(cpx + QPointF(-6.0, -6.0), cpx + QPointF(6.0,  6.0));
                p.drawLine(cpx + QPointF(-6.0,  6.0), cpx + QPointF(6.0, -6.0));

                if (!is_z_plane && cp.imag() >= -1e-4) {
                    p.setPen(QColor(Theme::ACCENT_PID));
                    p.setFont(QFont("Monospace", 8, QFont::Bold));
                    p.drawText(cpx + QPointF(8, 14), QString("s_CL(%1) [K=%2]")
                        .arg(QString::fromStdString(PRECISION.fmtComplex(cp)))
                        .arg(QString::fromStdString(PRECISION.fmt(live_k_val))));
                }
            }
        }

        // Toggleable 2nd-Order Dominance Overlay (-5*sigma_d Boundary, Dominant Pair Rings, & Dipoles)
        if (!is_z_plane && show_live_k_poles && show_2nd_order_check &&
            second_order_report.status != SecondOrderValidity::None)
        {
            QColor v_col = (second_order_report.status == SecondOrderValidity::Valid)    ? QColor("#34d399")
                         : (second_order_report.status == SecondOrderValidity::Marginal) ? QColor("#f59e0b")
                                                                                         : QColor("#ff5f56");

            // 1. Canceled Pole-Zero Dipole Links (≈ dipole)
            p.setFont(QFont("Monospace", 8, QFont::Bold));
            for (const auto& [dp, dz] : second_order_report.dipoles) {
                QPointF p_px = toPx(dp);
                QPointF z_px = toPx(dz);
                QColor dip_col(148, 163, 184, 190);
                p.setPen(QPen(dip_col, 1.4, Qt::DotLine));
                p.setBrush(Qt::NoBrush);
                p.drawLine(p_px, z_px);
                QPointF mid = 0.5 * (p_px + z_px);
                double rad = std::max(8.5, 0.5 * std::hypot(p_px.x() - z_px.x(), p_px.y() - z_px.y()) + 5.0);
                p.drawEllipse(mid, rad, rad);
                if (dp.imag() >= -1e-4) {
                    p.setPen(dip_col);
                    p.drawText(mid + QPointF(rad + 4.0, -4.0), "≈ dipole");
                }
            }

            // 2. -5*sigma_d Vertical Boundary + Subtle Negligible-Region Tint + Dominant Pair Halos
            if (second_order_report.has_dom_pair && second_order_report.sigma_d > 1e-9) {
                double sigma_5 = -5.0 * second_order_report.sigma_d;
                double x5_px = toPx({sigma_5, 0.0}).x();

                double shade_w = std::clamp(x5_px, 0.0, static_cast<double>(width()));
                if (shade_w > 1.0) {
                    QColor tint = v_col;
                    tint.setAlpha(16);
                    p.fillRect(QRectF(0.0, 0.0, shade_w, static_cast<double>(height())), tint);
                }

                if (x5_px >= -2.0 && x5_px <= width() + 2.0) {
                    p.setPen(QPen(v_col, 1.7, Qt::DashDotLine));
                    p.drawLine(QPointF(x5_px, 0.0), QPointF(x5_px, static_cast<double>(height())));
                }

                // Header badge anchored near -5*sigma_d (clamped inside viewport so it's always readable)
                QString tag = QString("← −5σd = %1  [%2]")
                    .arg(QString::fromStdString(PRECISION.fmt(sigma_5)))
                    .arg(second_order_report.badge_text);
                QFontMetrics fm(p.font());
                double tw = fm.horizontalAdvance(tag) + 12.0;
                double bx = std::clamp(x5_px - tw - 6.0, 8.0, std::max(8.0, static_cast<double>(width()) - tw - 8.0));
                QRectF box(bx, 34.0, tw, 19.0);
                QColor box_bg(Theme::BG_PANEL);
                box_bg.setAlpha(232);
                p.setBrush(box_bg);
                p.setPen(QPen(v_col, 1.2));
                p.drawRoundedRect(box, 3.5, 3.5);
                p.setPen(v_col);
                p.drawText(box, Qt::AlignCenter, tag);

                // Dominant Pole Pair Rings
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(v_col, 1.8));
                p.drawEllipse(toPx(second_order_report.dom_pole), 9.5, 9.5);
                if (second_order_report.omega_d > 1e-4) {
                    p.drawEllipse(toPx(std::conj(second_order_report.dom_pole)), 9.5, 9.5);
                }

                // Highlight Limiting / Violating Pole or Zero (when Marginal or Invalid)
                if (second_order_report.has_violator) {
                    p.setPen(QPen(v_col, 2.0, Qt::DashLine));
                    p.drawEllipse(toPx(second_order_report.violator_pt), 10.5, 10.5);
                    if (std::abs(second_order_report.violator_pt.imag()) > 1e-4) {
                        p.drawEllipse(toPx(std::conj(second_order_report.violator_pt)), 10.5, 10.5);
                    }
                }
            }
        }

        // =====================================================================
        // Angles of Departure (Complex Poles) & Arrival (Complex Zeros)
        // =====================================================================
        if (show_dep_arr_angles) {
            auto wrapDeg = [](double d) {
                double w = std::fmod(d + 180.0, 360.0);
                if (w <= 0.0) w += 360.0;
                return w - 180.0;
            };

            std::vector<DepArrInfo> dep_arr_list;

            // 1. Compute Angles of Departure for Complex Poles (|Im(p)| > 1e-4)
            for (size_t k = 0; k < poles.size(); ++k) {
                if (std::abs(poles[k].imag()) <= 1e-4) continue;
                // Deduplicate if repeated complex pole already processed
                bool seen = false;
                for (size_t prev = 0; prev < k; ++prev) {
                    if (std::abs(poles[prev] - poles[k]) < 1e-5) { seen = true; break; }
                }
                if (seen) continue;

                int mult = 0;
                double sum_p_deg = 0.0, sum_z_deg = 0.0;
                for (const auto& pj : poles) {
                    Complex d = poles[k] - pj;
                    if (std::abs(d) < 1e-5) ++mult;
                    else sum_p_deg += std::arg(d) * (180.0 / PI);
                }
                for (const auto& zi : zeros) {
                    Complex d = poles[k] - zi;
                    if (std::abs(d) >= 1e-5) sum_z_deg += std::arg(d) * (180.0 / PI);
                }
                int q = std::max(1, mult);
                double base_deg = (loop_gain_factor < 0.0) ? 0.0 : 180.0;
                for (int m = 0; m < q; ++m) {
                    double theta_dep = wrapDeg((base_deg + 360.0 * m + sum_z_deg - sum_p_deg) / q);
                    dep_arr_list.push_back({poles[k], theta_dep, true});
                }
            }

            // 2. Compute Angles of Arrival for Complex Zeros (|Im(z)| > 1e-4)
            for (size_t k = 0; k < zeros.size(); ++k) {
                if (std::abs(zeros[k].imag()) <= 1e-4) continue;
                bool seen = false;
                for (size_t prev = 0; prev < k; ++prev) {
                    if (std::abs(zeros[prev] - zeros[k]) < 1e-5) { seen = true; break; }
                }
                if (seen) continue;

                int mult = 0;
                double sum_p_deg = 0.0, sum_z_deg = 0.0;
                for (const auto& pj : poles) {
                    Complex d = zeros[k] - pj;
                    if (std::abs(d) >= 1e-5) sum_p_deg += std::arg(d) * (180.0 / PI);
                }
                for (const auto& zi : zeros) {
                    Complex d = zeros[k] - zi;
                    if (std::abs(d) < 1e-5) ++mult;
                    else sum_z_deg += std::arg(d) * (180.0 / PI);
                }
                int q = std::max(1, mult);
                double base_deg = (loop_gain_factor < 0.0) ? 0.0 : 180.0;
                for (int m = 0; m < q; ++m) {
                    double theta_arr = wrapDeg((base_deg + 360.0 * m - sum_z_deg + sum_p_deg) / q);
                    dep_arr_list.push_back({zeros[k], theta_arr, false});
                }
            }

            // 3. Render Reference 0° Line, Angle Arc, Tangent Vector Arrow & Callout Badge
            p.setFont(QFont("Monospace", 8, QFont::Bold));
            for (const auto& item : dep_arr_list) {
                QPointF orig_px = toPx(item.pt);
                QColor col(item.is_departure ? Theme::ACCENT_POLE : Theme::ACCENT_ZERO);

                // In screen coordinates, +X is right and -Y is up:
                double rad = item.angle_deg * (PI / 180.0);
                double ux =  std::cos(rad);
                double uy = -std::sin(rad); // Flip Y for screen pixels
                double vec_len = 36.0;

                // Horizontal 0° reference line
                p.setPen(QPen(col, 1.0, Qt::DotLine));
                p.drawLine(orig_px, orig_px + QPointF(24.0, 0.0));

                // Angle arc (Qt drawArc uses 1/16th of a degree, counter-clockwise from 3 o'clock)
                QRectF arc_rect(orig_px.x() - 15.0, orig_px.y() - 15.0, 30.0, 30.0);
                p.setPen(QPen(col, 1.1));
                p.setBrush(Qt::NoBrush);
                p.drawArc(arc_rect, 0, static_cast<int>(std::round(item.angle_deg * 16.0)));

                QPointF far_px = orig_px + QPointF(ux * vec_len, uy * vec_len);
                p.setPen(QPen(col, 1.8));
                p.drawLine(orig_px, far_px);

                // Arrowhead: for Departure, tip is at far_px pointing outward;
                //            for Arrival, tip is near orig_px pointing inward toward the zero!
                QPointF tip_px = item.is_departure ? far_px : (orig_px + QPointF(ux * 8.0, uy * 8.0));
                double dir = item.is_departure ? 1.0 : -1.0;
                double adx = dir * ux, ady = dir * uy;
                double apx = -ady, apy = adx;
                double alen = 8.0, aw = 3.8;
                QPointF base_px(tip_px.x() - adx * alen, tip_px.y() - ady * alen);

                QPolygonF head;
                head << tip_px
                     << QPointF(base_px.x() + apx * aw, base_px.y() + apy * aw)
                     << QPointF(base_px.x() - apx * aw, base_px.y() - apy * aw);
                p.setPen(QPen(QColor(Theme::BG_PLOT), 0.7));
                p.setBrush(col);
                p.drawPolygon(head);

                // Callout badge showing θ_dep or θ_arr
                QString tag = QString("%1=%2°")
                    .arg(item.is_departure ? "θdep" : "θarr")
                    .arg(QString::fromStdString(PRECISION.fmt(item.angle_deg, true)));
                QFontMetrics fm(p.font());
                int tw = fm.horizontalAdvance(tag) + 10;
                double bx = far_px.x() + (ux >= 0.0 ? 4.0 : -tw - 4.0);
                double by = far_px.y() + (uy >= 0.0 ? 2.0 : -18.0);
                QRectF box(bx, by, tw, 17);

                p.setBrush(badge_bg);
                p.setPen(QPen(col, 1.0));
                p.drawRoundedRect(box, 3, 3);
                p.setPen(col);
                p.drawText(box, Qt::AlignCenter, tag);
            }
        }

        // Test Point (Green when ON RL, Orange when OFF RL)
        if (show_test_point) {
            QColor tp_col(is_on_rl ? Theme::ACCENT_PID : Theme::ACCENT_OPEN);
            if (is_on_rl) {
                p.setPen(QPen(tp_col, 1.5));
                p.setBrush(Qt::NoBrush);
                p.drawEllipse(tp_px, 9.0, 9.0);
            }
            p.setPen(QPen(Qt::white, 1.5));
            p.setBrush(tp_col);
            p.drawEllipse(tp_px, 5.5, 5.5);

            p.setPen(tp_col);
            p.setFont(QFont("Monospace", 9, QFont::Bold));
            QString coord_str;
            if (polar_display_mode) {
                double r_mag = std::abs(test_point);
                double ang_d = std::arg(test_point) * (180.0 / PI);
                coord_str = QString("%1∠%2°")
                    .arg(QString::fromStdString(PRECISION.fmt(r_mag)))
                    .arg(QString::fromStdString(PRECISION.fmt(ang_d)));
            } else {
                coord_str = QString::fromStdString(PRECISION.fmtComplex(test_point));
            }

            QString tag = is_z_plane
                ? QString("z (%1) [%2]").arg(coord_str, is_on_rl ? "ON RL" : "OFF RL")
                : QString("s (%1) [%2]").arg(coord_str, is_on_rl ? "ON RL" : "OFF RL");
            p.drawText(tp_px + QPointF(10, -8), tag);
        } 
        // Corner Asymptote Math Pill (visible strictly when Asymptotes checkbox is ON)
        if (!is_z_plane && show_asymp && !asymp_info_str.isEmpty()) {
            p.setFont(QFont("Monospace", 8, QFont::Bold));
            QFontMetrics fm(p.font());
            int tw = std::min(width() - 20, fm.horizontalAdvance(asymp_info_str) + 14);
            QRectF pill(10.0, height() - 26.0, tw, 19.0);
            QColor acol(Theme::ACCENT_ASYMP);
            p.setBrush(badge_bg);
            p.setPen(QPen(acol, 1.1));
            p.drawRoundedRect(pill, 4.0, 4.0);
            p.setPen(acol);
            p.drawText(pill, Qt::AlignCenter, fm.elidedText(asymp_info_str, Qt::ElideRight, tw - 8));
        }
    }

    void mousePressEvent(QMouseEvent* e) override {
        setFocus();
        last_cursor_px = e->position();
        has_cursor_pos = true;
        if (e->button() == Qt::RightButton || e->button() == Qt::MiddleButton ||
            (e->button() == Qt::LeftButton && (e->modifiers() & Qt::ControlModifier))) {
            if (!user_bounds_set) computeAutoBounds();
            enforceAspectRatio();
            user_bounds_set = true;
            panning = true;
            pan_start_px = e->pos();
            setCursor(Qt::ClosedHandCursor);
            return;
        }
        if (e->button() == Qt::LeftButton && show_test_point) {
            user_bounds_set = true;
            Complex clicked_pt = pxToComplex(e->pos());
            // Snap to nearest spec intersection if clicked within 12 pixels
            for (const auto& ix : current_intersections) {
                QPointF ipx = toPx(ix.pt);
                if (std::hypot(e->pos().x() - ipx.x(), e->pos().y() - ipx.y()) <= 12.0) {
                    clicked_pt = ix.pt;
                    break;
                }
            }
            for (const auto& cp : critical_points) {
                QPointF cpx = toPx(cp.pt);
                if (std::hypot(e->pos().x() - cpx.x(), e->pos().y() - cpx.y()) <= 12.0) {
                    clicked_pt = cp.pt;
                    break;
                }
            }
            if (!is_z_plane && show_asymp && has_asymp_centroid) {
                QPointF apx = toPx(asymp_centroid);
                if (std::hypot(e->pos().x() - apx.x(), e->pos().y() - apx.y()) <= 12.0) {
                    clicked_pt = asymp_centroid;
                }
            }

            test_point = clicked_pt;
            if (onPointSelected) onPointSelected(test_point);
            update();
        } else if (e->button() == Qt::RightButton || e->button() == Qt::MiddleButton) {
            user_bounds_set = true;
            panning = true;
            pan_start_px = e->pos();
            setCursor(Qt::ClosedHandCursor);
        }
    }

    void mouseMoveEvent(QMouseEvent* e) override {
        last_cursor_px = e->position();
        has_cursor_pos = true;

        if (panning) {
            double ew = std::max(1, width() - 48);
            double eh = std::max(1, height() - 48);
            double dr = -double(e->pos().x() - pan_start_px.x()) / ew * (max_r - min_r);
            double di =  double(e->pos().y() - pan_start_px.y()) / eh * (max_i - min_i);
            min_r += dr; max_r += dr;
            min_i += di; max_i += di;
            pan_start_px = e->pos();
            update();
            return;
        }
        if (e->buttons() & Qt::LeftButton) {
            test_point = pxToComplex(e->pos());
            if (onPointSelected) onPointSelected(test_point);
            update();
        } else if (!is_z_plane) {
            auto fmt2ndOrderTip = [&](const QString& hdr, Complex pt, double k_val) {
                double wn = std::abs(pt);
                double z  = (wn > 1e-9) ? std::clamp(-pt.real() / wn, -1.0, 1.0) : 0.0;
                QString tip = QString("<b>%1</b><br/>s = %2<br/>%3 = %4  |  ωn = %5 rad/s")
                    .arg(hdr, QString::fromStdString(PRECISION.fmtComplex(pt)),
                         param_sym, QString::fromStdString(PRECISION.fmt(k_val)),
                         QString::fromStdString(PRECISION.fmt(wn)));
                if (pt.real() < -1e-6) {
                    double ts = 4.0 / (-pt.real());
                    double os = (z > 0.0 && z < 1.0) ? niseOsFromZeta(z) : 0.0;
                    QString tp_s = (std::abs(pt.imag()) > 1e-5)
                        ? (QString::fromStdString(PRECISION.fmt(PI / std::abs(pt.imag()))) + " s")
                        : "∞ (Real)";
                    tip += QString("<hr/><b>2nd-Order Est.:</b> ζ = %1 (%OS = %2%)<br/>Ts (±2%) ≈ %3 s  |  Tp ≈ %4")
                        .arg(QString::fromStdString(PRECISION.fmt(z)))
                        .arg(QString::fromStdString(PRECISION.fmt(os)))
                        .arg(QString::fromStdString(PRECISION.fmt(ts)))
                        .arg(tp_s);
                }
                return tip;
            };

            QString hover_tip;
            for (const auto& ix : current_intersections) {
                QPointF ipx = toPx(ix.pt);
                if (std::hypot(e->pos().x() - ipx.x(), e->pos().y() - ipx.y()) <= 13.0) {
                    hover_tip = fmt2ndOrderTip(QString("[%1] Intersection (Click to snap)").arg(ix.spec_tag), ix.pt, ix.gain_k);
                    break;
                }
            }
            if (hover_tip.isEmpty()) {
                for (const auto& cp : critical_points) {
                    if (cp.label_tag == "jω") continue; // Badge already displays jω, K, and ωn
                    QPointF cpx = toPx(cp.pt);
                    if (std::hypot(e->pos().x() - cpx.x(), e->pos().y() - cpx.y()) <= 13.0) {
                        QString role = (cp.label_tag == "jω") ? "[jω] Marginal Stability Crossing (Click to snap)"
                                                              : QString("[%1] Real-Axis Break Point / ζ=1 (Click to snap)").arg(cp.label_tag);
                        hover_tip = fmt2ndOrderTip(role, cp.pt, cp.gain_k);
                        break;
                    }
                }
            }
            if (hover_tip.isEmpty() && show_live_k_poles) {
                for (const auto& clp : live_cl_poles) {
                    QPointF cpx = toPx(clp);
                    if (std::hypot(e->pos().x() - cpx.x(), e->pos().y() - cpx.y()) <= 13.0) {
                        hover_tip = fmt2ndOrderTip("Closed-Loop Pole", clp, live_k_val);
                        break;
                    }
                }
            }
            if (hover_tip.isEmpty() && show_asymp && has_asymp_centroid) {
                QPointF apx = toPx(asymp_centroid);
                if (std::hypot(e->pos().x() - apx.x(), e->pos().y() - apx.y()) <= 13.0) {
                    hover_tip = QString("<b>%1</b><br/>(Click to snap Test Point)").arg(asymp_info_str.toHtmlEscaped());
                }
            }
            if (!hover_tip.isEmpty()) {
                QToolTip::showText(e->globalPosition().toPoint(),
                    QString("<div style='padding:4px;'>%1</div>").arg(hover_tip), this);
            } else {
                QToolTip::hideText();
            }
        }
    }

    void mouseReleaseEvent(QMouseEvent*) override {
        panning = false;
        setCursor(Qt::CrossCursor);
    }

    bool event(QEvent* ev) override {
        if (ev->type() == QEvent::NativeGesture) {
            auto* nge = static_cast<QNativeGestureEvent*>(ev);
            if (nge->gestureType() == Qt::ZoomNativeGesture) {
                double factor = std::clamp(1.0 - nge->value(), 0.5, 2.0);
                zoomAt(factor, currentZoomAnchor());
                return true;
            }
        }
        return QWidget::event(ev);
    }

    void wheelEvent(QWheelEvent* e) override {
        if (!e->position().isNull() && rect().contains(e->position().toPoint())) {
            last_cursor_px = e->position();
            has_cursor_pos = true;
        }
        double dy = !e->pixelDelta().isNull()
            ? (e->pixelDelta().y() * 1.5)
            : double(e->angleDelta().y());
        if (std::abs(dy) < 1e-6) return;

        zoomAt(std::pow(0.82, dy / 120.0), currentZoomAnchor());
        e->accept();
    }

    void keyPressEvent(QKeyEvent* e) override {
        switch (e->key()) {
            case Qt::Key_Plus:
            case Qt::Key_Equal:
            case Qt::Key_BracketRight:
                zoomKeyboard(true); e->accept(); return;
            case Qt::Key_Minus:
            case Qt::Key_Underscore:
            case Qt::Key_BracketLeft:
                zoomKeyboard(false); e->accept(); return;
            case Qt::Key_0:
            case Qt::Key_R:
                resetView(); e->accept(); return;
            case Qt::Key_Left:
                panByFraction(-0.08, 0.0); e->accept(); return;
            case Qt::Key_Right:
                panByFraction(0.08, 0.0); e->accept(); return;
            case Qt::Key_Up:
                panByFraction(0.0, 0.08); e->accept(); return;
            case Qt::Key_Down:
                panByFraction(0.0, -0.08); e->accept(); return;
            default:
                QWidget::keyPressEvent(e);
        }
    }
};

