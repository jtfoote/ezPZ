#pragma once
#include "TimeResponseCanvas.h"
#include <QDialog>
#include <QStackedWidget>
#include <QButtonGroup>

// =============================================================================
// Nise Ch. 10 & Ch. 11 Frequency-Response <-> 2nd-Order Transient Helpers
// =============================================================================
inline double nisePmFromZeta(double zeta) {
    if (zeta <= 0.0) return 0.0;
    double z2 = zeta * zeta;
    double denom = std::sqrt(std::max(1e-15, -2.0 * z2 + std::sqrt(1.0 + 4.0 * z2 * z2)));
    return std::atan2(2.0 * zeta, denom) * (180.0 / PI);
}

inline double niseZetaFromPm(double pm_deg) {
    if (pm_deg <= 0.0) return 0.0;
    if (pm_deg >= 89.999) return 50.0;
    double rad = pm_deg * (PI / 180.0);
    return 0.5 * std::sin(rad) / std::sqrt(std::max(1e-12, std::cos(rad)));
}

inline double niseBwFactorFromZeta(double zeta) {
    double z = std::max(0.0, zeta);
    double z2 = z * z;
    double inner = (1.0 - 2.0 * z2) + std::sqrt(std::max(0.0, 4.0 * z2 * z2 - 4.0 * z2 + 2.0));
    return std::sqrt(std::max(1e-12, inner));
}

inline double niseBwFromZetaWn(double zeta, double wn) {
    return std::max(0.0, wn) * niseBwFactorFromZeta(zeta);
}

inline double niseWnFromBwZeta(double w_bw, double zeta) {
    return std::max(0.0, w_bw) / std::max(1e-12, niseBwFactorFromZeta(zeta));
}

inline double niseTsFromBwZeta(double w_bw, double zeta) {
    if (w_bw <= 1e-12 || zeta <= 1e-12) return std::numeric_limits<double>::infinity();
    return 4.0 / (zeta * niseWnFromBwZeta(w_bw, zeta));
}

inline double niseTpFromBwZeta(double w_bw, double zeta) {
    if (w_bw <= 1e-12 || zeta >= 1.0) return std::numeric_limits<double>::infinity();
    double wn = niseWnFromBwZeta(w_bw, std::max(0.0, zeta));
    return PI / (wn * std::sqrt(std::max(1e-12, 1.0 - zeta * zeta)));
}

// Open-loop 0 dB gain crossover ω_gc <-> ω_n (for printed open-loop Bode plots like Q5c)
inline double niseWgcFactorFromZeta(double zeta) {
    double z = std::max(0.0, zeta);
    double z2 = z * z;
    double inner = std::sqrt(1.0 + 4.0 * z2 * z2) - 2.0 * z2;
    return std::sqrt(std::max(1e-12, inner));
}

inline double niseWnFromWgcZeta(double w_gc, double zeta) {
    return std::max(0.0, w_gc) / std::max(1e-12, niseWgcFactorFromZeta(zeta));
}

inline double niseTsFromWgcZeta(double w_gc, double zeta) {
    if (w_gc <= 1e-12 || zeta <= 1e-12) return std::numeric_limits<double>::infinity();
    return 4.0 / (zeta * niseWnFromWgcZeta(w_gc, zeta));
}

inline double niseTpFromWgcZeta(double w_gc, double zeta) {
    if (w_gc <= 1e-12 || zeta >= 1.0) return std::numeric_limits<double>::infinity();
    double wn = niseWnFromWgcZeta(w_gc, std::max(0.0, zeta));
    return PI / (wn * std::sqrt(std::max(1e-12, 1.0 - zeta * zeta)));
}

inline double nisePmFromOs(double os_pct) {
    return nisePmFromZeta(niseZetaFromOs(os_pct));
}

inline double niseOsFromPm(double pm_deg) {
    return niseOsFromZeta(niseZetaFromPm(pm_deg));
}

inline double niseKFromGmShift(double k_cur, double gm_cur_db, double gm_req_db) {
    return k_cur * std::pow(10.0, (gm_cur_db - gm_req_db) / 20.0);
}

// =============================================================================
// Polynomial Formatting Helper for Symbolic & Numerical Closed-Loop T(s)
// =============================================================================
inline std::string formatComplexPolyDesc(const std::vector<Complex>& coeffs, const std::string& var = "s") {
    int deg = static_cast<int>(coeffs.size()) - 1;
    std::string out;
    for (int i = 0; i <= deg; ++i) {
        double c = coeffs[i].real();
        if (std::abs(c) < 1e-9) continue;
        int p = deg - i;
        bool neg = (c < 0.0);
        double ac = std::abs(c);
        if (!out.empty()) out += neg ? " - " : " + ";
        else if (neg) out += "-";

        bool show_num = (std::abs(ac - 1.0) > 1e-7) || (p == 0);
        if (show_num) out += PRECISION.fmt(ac);
        if (p >= 1) {
            out += var;
            if (p >= 2) out += "^" + std::to_string(p);
        }
    }
    return out.empty() ? "0" : out;
}

// =============================================================================
// Tab 1–5 Reusable Feedback Path Bar: s-Plane H(s) & z-Plane H_fb(z)
// =============================================================================
class FeedbackConfigBar : public QWidget {
    Q_OBJECT
public:
    QRadioButton *unity_rb, *custom_rb;
    QPushButton *view_mode_btn;
    bool show_closed_loop_ts = false;
    QLineEdit *h_num_edit, *h_den_edit;
    QWidget *custom_row;
    QString domain_var;
    bool updating = false;
    bool p_cards_authoritative = false;
    std::function<void()> onChanged;
    PoleZeroEditorCard* h_poles_card = nullptr;
    PoleZeroEditorCard* h_zeros_card = nullptr;

    explicit FeedbackConfigBar(const QString& var_sym = "s", const QString& fb_sym = "H", QWidget* parent = nullptr)
        : QWidget(parent), domain_var(var_sym)
    {
        auto* vl = new QVBoxLayout(this);
        vl->setContentsMargins(0, 2, 0, 2);
        vl->setSpacing(3);

        auto* top_r = new FlowLayout(nullptr, 0, 8, 3);
        auto* lbl = new QLabel(QString("Feedback %1(%2):").arg(fb_sym, var_sym));
        lbl->setStyleSheet("color: #94a3b8; font-size: 10px; font-weight: bold; border: none;");
        unity_rb  = new QRadioButton(QString("Unity (%1=1)").arg(fb_sym));
        custom_rb = new QRadioButton(QString("Custom %1(%2)").arg(fb_sym, var_sym));
        unity_rb->setChecked(true);
        for (auto* rb : {unity_rb, custom_rb}) {
            rb->setStyleSheet(QString("QRadioButton { color: %1; font-weight: bold; font-size: 10px; border: none; }").arg(Theme::TEXT_PRIMARY));
        }

        // Toggle between displaying G(s) & H(s) vs. Closed-Loop T(s)
        QString fwd_sym = (var_sym == "s") ? "G(s), H(s)" : "H(z), H_fb(z)";
        view_mode_btn = new QPushButton(QString("Formula: %1").arg(fwd_sym));
        view_mode_btn->setCursor(Qt::PointingHandCursor);
        view_mode_btn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        view_mode_btn->setStyleSheet(QString(
            "QPushButton { background-color: %1; color: %2; border: 1px solid %3; border-radius: 4px; padding: 2px 7px; font-size: 10px; font-weight: bold; }"
            "QPushButton:hover { border-color: %2; }"
        ).arg(Theme::BG_INPUT, Theme::ACCENT_ZERO, Theme::BORDER_INPUT));

        top_r->addWidget(lbl);
        top_r->addWidget(unity_rb);
        top_r->addWidget(custom_rb);
        top_r->addWidget(view_mode_btn);
        vl->addLayout(top_r);

        custom_row = new QWidget();
        custom_row->setStyleSheet("background: transparent; border: none;");
        auto* cr_vl = new QVBoxLayout(custom_row);
        cr_vl->setContentsMargins(0, 2, 0, 0);
        cr_vl->setSpacing(4);

        // Tier 1: Num_H and Den_H polynomial inputs
        auto* cr_l = new QHBoxLayout();
        cr_l->setContentsMargins(0, 0, 0, 0);
        cr_l->setSpacing(4);

        auto* nh_lbl = new QLabel(QString("Num_%1:").arg(fb_sym));
        nh_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; font-weight: bold; border:none;").arg(Theme::TEXT_SECONDARY));
        h_num_edit = makeDarkEntry("1");
        h_num_edit->setMinimumWidth(45);

        auto* dh_lbl = new QLabel(QString("Den_%1:").arg(fb_sym));
        dh_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; font-weight: bold; border:none;").arg(Theme::TEXT_SECONDARY));
        h_den_edit = makeDarkEntry("1");
        h_den_edit->setMinimumWidth(45);

        auto* solve_h_btn = makeActionBtn("Solve H", Theme::TEXT_PRIMARY);
        solve_h_btn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);

        cr_l->addWidget(nh_lbl);
        cr_l->addWidget(h_num_edit, 1);
        cr_l->addWidget(dh_lbl);
        cr_l->addWidget(h_den_edit, 1);
        cr_l->addWidget(solve_h_btn);
        cr_vl->addLayout(cr_l);

        // Tier 2: Editable H(s) / H_fb(z) Poles (×) & Zeros (○) Tables
        auto* hpz_row = new QHBoxLayout();
        hpz_row->setContentsMargins(0, 2, 0, 0);
        hpz_row->setSpacing(6);
        QString h_tag = QString("%1(%2)").arg(fb_sym, var_sym);
        double def_hp = (var_sym == "z") ? 0.5 : -2.0;
        double def_hz = (var_sym == "z") ? 0.2 : -4.0;
        h_poles_card = new PoleZeroEditorCard(h_tag + " Poles (×)", Theme::ACCENT_POLE, def_hp);
        h_zeros_card = new PoleZeroEditorCard(h_tag + " Zeros (○)", Theme::ACCENT_ZERO, def_hz);
        hpz_row->addWidget(h_poles_card, 1);
        hpz_row->addWidget(h_zeros_card, 1);
        cr_vl->addLayout(hpz_row);

        custom_row->setVisible(false);
        vl->addWidget(custom_row);

        connect(unity_rb, &QRadioButton::toggled, this, [this](bool is_unity) {
            custom_row->setVisible(!is_unity);
            if (!updating && onChanged) onChanged();
        });
        connect(view_mode_btn, &QPushButton::clicked, this, [this]() {
            show_closed_loop_ts = !show_closed_loop_ts;
            QString fwd_s = (domain_var == "s") ? "G(s), H(s)" : "H(z), H_fb(z)";
            QString cl_s  = (domain_var == "s") ? "Closed-Loop T(s)" : "Closed-Loop T(z)";
            view_mode_btn->setText(QString("Formula: %1").arg(show_closed_loop_ts ? cl_s : fwd_s));
            view_mode_btn->setStyleSheet(QString(
                "QPushButton { background-color: %1; color: %2; border: 1px solid %2; border-radius: 4px; padding: 2px 8px; font-size: 10px; font-weight: bold; }"
            ).arg(Theme::BG_INPUT, show_closed_loop_ts ? Theme::ACCENT_PID : Theme::ACCENT_ZERO));
            if (!updating && onChanged) onChanged();
        });

        auto onPolyEdited = [this]() {
            if (updating) return;
            updating = true;
            try {
                auto pn = parsePolynomialInput(h_num_edit->text().toStdString());
                auto pd = parsePolynomialInput(h_den_edit->text().toStdString());
                if (h_zeros_card) h_zeros_card->setValues(pn.roots);
                if (h_poles_card) h_poles_card->setValues(pd.roots);
            } catch (...) {}
            updating = false;
            if (onChanged) onChanged();
        };

        connect(h_num_edit, &QLineEdit::returnPressed, this, onPolyEdited);
        connect(h_den_edit, &QLineEdit::returnPressed, this, onPolyEdited);
        connect(solve_h_btn, &QPushButton::clicked, this, onPolyEdited);

        h_poles_card->onValuesChanged = [this]() {
            if (updating) return;
            updating = true;
            p_cards_authoritative = true;
            h_den_edit->setText(QString::fromStdString(
                formatPolynomialFromRoots(h_poles_card->getValues(), domain_var.toStdString())));
            updating = false;
            if (onChanged) onChanged();
            p_cards_authoritative = false;
        };

        h_zeros_card->onValuesChanged = [this]() {
            if (updating) return;
            updating = true;
            p_cards_authoritative = true;
            // Preserve current leading gain in h_num_edit / h_den_edit before reformatting roots
            double cur_gain = 1.0;
            try {
                auto pn = parsePolynomialInput(h_num_edit->text().toStdString());
                auto pd = parsePolynomialInput(h_den_edit->text().toStdString());
                if (std::abs(pd.leading_gain) > 1e-12) cur_gain = pn.leading_gain / pd.leading_gain;
            } catch (...) {}
            auto z_vals = h_zeros_card->getValues();
            std::string monic = formatPolynomialFromRoots(z_vals, domain_var.toStdString());
            if (std::abs(cur_gain - 1.0) > 1e-9) {
                monic = z_vals.empty() ? PRECISION.fmt(cur_gain) : (PRECISION.fmt(cur_gain) + " * (" + monic + ")");
            }
            h_num_edit->setText(QString::fromStdString(monic));
            updating = false;
            if (onChanged) onChanged();
            p_cards_authoritative = false;
        };
    }

    // Helper: returns either "G(s) = ..., H(s) = ..." OR "T(s) = Num_T(s) / Den_T(s)" based on toggle!
    std::string formatActiveLatexS(const SharedSystemModel* m, bool include_ctrl = true) const {
        bool use_ctrl = include_ctrl && m->isControllerEnabledS();
        if (!show_closed_loop_ts) {
            std::string gs_ltx = formatTransferFunctionLatex(m->poles, m->zeros, m->plant_gain, "s", "G");
            if (use_ctrl) {
                auto [nc, dc] = m->activeControllerPolynomialsS();
                std::string c_ltx = (dc.size() <= 1 && std::abs(dc.back().real() - 1.0) < 1e-9)
                    ? ("C(s) = " + formatComplexPolyDesc(nc, "s"))
                    : ("C(s) = \\frac{" + formatComplexPolyDesc(nc, "s") + "}{" + formatComplexPolyDesc(dc, "s") + "}");
                gs_ltx = c_ltx + " , \\; " + gs_ltx;
            }
            if (!m->unity_feedback_s) {
                gs_ltx += " , \\; " + formatTransferFunctionLatex(m->h_poles, m->h_zeros, m->h_gain, "s", "H");
            } else {
                gs_ltx += " , \\; H(s) = 1";
            }
            return gs_ltx;
        }
        auto [num_g, den_g] = ComplexTransferFunctionSimulator::buildPlantPolynomials(m->poles, m->zeros, m->plant_gain);
        auto [num_c, den_c] = use_ctrl
            ? m->activeControllerPolynomialsS()
            : std::make_pair(Poly{Complex(1.0, 0.0)}, Poly{Complex(1.0, 0.0)});
        Poly num_h = {Complex(1.0, 0.0)}, den_h = {Complex(1.0, 0.0)};
        if (!m->unity_feedback_s) {
            std::tie(num_h, den_h) = ComplexTransferFunctionSimulator::buildPlantPolynomials(m->h_poles, m->h_zeros, m->h_gain);
        }
        auto num_cg = polyMul(num_c, num_g);
        auto den_cg = polyMul(den_c, den_g);
        auto num_t  = polyMul(num_cg, den_h);
        auto den_t  = polyAdd(polyMul(den_cg, den_h), polyMul(num_cg, num_h));
        return "T(s) = \\frac{" + formatComplexPolyDesc(num_t, "s") + "}{" + formatComplexPolyDesc(den_t, "s") + "}";
    }

    std::string formatActiveLatexZ(const SharedSystemModel* m, bool include_ctrl = true) const {
        bool use_ctrl = include_ctrl && m->isControllerEnabledZ();
        if (!show_closed_loop_ts) {
            std::string hz_ltx = formatTransferFunctionLatex(m->z_poles, m->z_zeros, m->filter_gain, "z", "H");
            if (use_ctrl) {
                hz_ltx = formatTransferFunctionLatex(m->cz_poles, m->cz_zeros, m->cz_gain, "z", "C") + " , \\; " + hz_ltx;
            }
            if (!m->unity_feedback_z) {
                hz_ltx += " , \\; " + formatTransferFunctionLatex(m->hz_fb_poles, m->hz_fb_zeros, m->hz_fb_gain, "z", "H_{\\mathrm{fb}}");
            } else {
                hz_ltx += " , \\; H_{\\mathrm{fb}}(z) = 1";
            }
            return hz_ltx;
        }
        auto [num_g, den_g] = ComplexTransferFunctionSimulator::buildPlantPolynomials(m->z_poles, m->z_zeros, m->filter_gain);
        auto [num_c, den_c] = use_ctrl
            ? m->activeControllerPolynomialsZ()
            : std::make_pair(Poly{Complex(1.0, 0.0)}, Poly{Complex(1.0, 0.0)});
        Poly num_h = {Complex(1.0, 0.0)}, den_h = {Complex(1.0, 0.0)};
        if (!m->unity_feedback_z) {
            std::tie(num_h, den_h) = ComplexTransferFunctionSimulator::buildPlantPolynomials(m->hz_fb_poles, m->hz_fb_zeros, m->hz_fb_gain);
        }
        auto num_cg = polyMul(num_c, num_g);
        auto den_cg = polyMul(den_c, den_g);
        auto num_t  = polyMul(num_cg, den_h);
        auto den_t  = polyAdd(polyMul(den_cg, den_h), polyMul(num_cg, num_h));
        return "T(z) = \\frac{" + formatComplexPolyDesc(num_t, "z") + "}{" + formatComplexPolyDesc(den_t, "z") + "}";
    }

    void syncToModelS(SharedSystemModel* m) {
        m->unity_feedback_s = unity_rb->isChecked();
        m->h_num_str = h_num_edit->text().toStdString();
        m->h_den_str = h_den_edit->text().toStdString();
        if (!m->unity_feedback_s) {
            if (p_cards_authoritative && h_poles_card && h_zeros_card) {
                m->h_poles = h_poles_card->getValues();
                m->h_zeros = h_zeros_card->getValues();
            } else {
                try {
                    auto pn = parsePolynomialInput(m->h_num_str);
                    auto pd = parsePolynomialInput(m->h_den_str);
                    m->h_zeros = pn.roots;
                    m->h_poles = pd.roots;
                    m->h_gain  = pn.leading_gain / std::max(std::abs(pd.leading_gain), 1e-12);
                    updating = true;
                    if (h_poles_card) h_poles_card->setValues(m->h_poles);
                    if (h_zeros_card) h_zeros_card->setValues(m->h_zeros);
                    updating = false;
                } catch (...) {
                    if (h_poles_card) m->h_poles = h_poles_card->getValues();
                    if (h_zeros_card) m->h_zeros = h_zeros_card->getValues();
                }
            }
        }
    }

    void loadFromModelS(const SharedSystemModel* m) {
        updating = true;
        unity_rb->setChecked(m->unity_feedback_s);
        custom_rb->setChecked(!m->unity_feedback_s);
        custom_row->setVisible(!m->unity_feedback_s);
        h_num_edit->setText(QString::fromStdString(m->h_num_str));
        h_den_edit->setText(QString::fromStdString(m->h_den_str));
        if (h_poles_card) h_poles_card->setValues(m->h_poles);
        if (h_zeros_card) h_zeros_card->setValues(m->h_zeros);
        updating = false;
    }

    void syncToModelZ(SharedSystemModel* m) {
        m->unity_feedback_z = unity_rb->isChecked();
        m->hz_fb_num_str = h_num_edit->text().toStdString();
        m->hz_fb_den_str = h_den_edit->text().toStdString();
        if (!m->unity_feedback_z) {
            if (p_cards_authoritative && h_poles_card && h_zeros_card) {
                m->hz_fb_poles = h_poles_card->getValues();
                m->hz_fb_zeros = h_zeros_card->getValues();
            } else {
                try {
                    auto pn = parsePolynomialInput(m->hz_fb_num_str);
                    auto pd = parsePolynomialInput(m->hz_fb_den_str);
                    m->hz_fb_zeros = pn.roots;
                    m->hz_fb_poles = pd.roots;
                    m->hz_fb_gain  = pn.leading_gain / std::max(std::abs(pd.leading_gain), 1e-12);
                    updating = true;
                    if (h_poles_card) h_poles_card->setValues(m->hz_fb_poles);
                    if (h_zeros_card) h_zeros_card->setValues(m->hz_fb_zeros);
                    updating = false;
                } catch (...) {
                    if (h_poles_card) m->hz_fb_poles = h_poles_card->getValues();
                    if (h_zeros_card) m->hz_fb_zeros = h_zeros_card->getValues();
                }
            }
        }
    }

    void loadFromModelZ(const SharedSystemModel* m) {
        updating = true;
        unity_rb->setChecked(m->unity_feedback_z);
        custom_rb->setChecked(!m->unity_feedback_z);
        custom_row->setVisible(!m->unity_feedback_z);
        h_num_edit->setText(QString::fromStdString(m->hz_fb_num_str));
        h_den_edit->setText(QString::fromStdString(m->hz_fb_den_str));
        if (h_poles_card) h_poles_card->setValues(m->hz_fb_poles);
        if (h_zeros_card) h_zeros_card->setValues(m->hz_fb_zeros);
        updating = false;
    }
};

// =============================================================================
// Unified Continuous-Time Series Controller Block: C(s) [PID Gains <-> Pole-Zero]
// Flat desktop-instrument aesthetic (no emojis, segmented mode toggle, Filter N)
// =============================================================================
class UnifiedControllerCard : public QFrame {
    Q_OBJECT
public:
    QCheckBox* enable_chk = nullptr;
    QPushButton *mode_pid_btn = nullptr, *mode_tf_btn = nullptr, *synth_btn = nullptr;
    QWidget* body_w = nullptr;
    QStackedWidget* view_stack = nullptr;

    // Page 0: PID Gains + Derivative Filter N
    QFrame* finite_pole_notice = nullptr;
    QWidget* pid_controls_w = nullptr;
    QLineEdit *kp_edit = nullptr, *ki_edit = nullptr, *kd_edit = nullptr, *n_filter_edit = nullptr;
    QSlider *kp_slider = nullptr, *ki_slider = nullptr, *kd_slider = nullptr;
    QCheckBox* deriv_filter_chk = nullptr;

    // Page 1: Pole-Zero / Rational Transfer Function Gc(s)
    QLineEdit *c_num_edit = nullptr, *c_den_edit = nullptr, *kc_edit = nullptr;
    PoleZeroEditorCard *c_poles_card = nullptr, *c_zeros_card = nullptr;

    // Shared Live Formula Readout
    MathFormulaWidget* c_math_w = nullptr;

    int active_mode = 0; // 0 = PID Gains, 1 = Pole-Zero TF
    bool updating = false;
    bool p_cards_authoritative = false;
    SharedSystemModel* bound_model = nullptr;

    std::function<void()> onChanged;
    std::function<void()> onOpenSynthesizer;

    explicit UnifiedControllerCard(QWidget* parent = nullptr) : QFrame(parent) {
        setStyleSheet(QString(
            "UnifiedControllerCard { background-color: %1; border: none; border-bottom: 1px solid %2; border-radius: 0px; }"
        ).arg(Theme::BG_PANEL, Theme::BORDER_PANEL));

        auto* vl = new QVBoxLayout(this);
        vl->setContentsMargins(10, 7, 10, 7);
        vl->setSpacing(6);

        // --- Top Instrument Header Bar ---
        auto* hdr = new QHBoxLayout();
        hdr->setContentsMargins(0, 0, 0, 0);
        hdr->setSpacing(6);

        enable_chk = new QCheckBox("Controller C(s)");
        enable_chk->setChecked(false);
        enable_chk->setCursor(Qt::PointingHandCursor);
        enable_chk->setStyleSheet(QString(
            "QCheckBox { color: %1; font-weight: bold; font-size: 11px; border: none; spacing: 6px; }"
        ).arg(Theme::TEXT_PRIMARY));

        // Flat Segmented Mode Switcher: [ PID Gains | Pole-Zero ]
        auto* seg_frame = new QFrame();
        seg_frame->setStyleSheet(QString(
            "QFrame { background-color: %1; border: 1px solid %2; border-radius: 3px; }"
        ).arg(Theme::BG_INPUT, Theme::BORDER_INPUT));
        auto* seg_l = new QHBoxLayout(seg_frame);
        seg_l->setContentsMargins(1, 1, 1, 1);
        seg_l->setSpacing(1);

        mode_pid_btn = new QPushButton("PID Gains");
        mode_tf_btn  = new QPushButton("Pole-Zero");
        for (auto* b : {mode_pid_btn, mode_tf_btn}) {
            b->setCursor(Qt::PointingHandCursor);
            b->setFixedHeight(20);
        }
        seg_l->addWidget(mode_pid_btn);
        seg_l->addWidget(mode_tf_btn);

        synth_btn = new QPushButton("Synthesize");
        synth_btn->setCursor(Qt::PointingHandCursor);
        synth_btn->setFixedHeight(22);
        synth_btn->setVisible(false);
        synth_btn->setStyleSheet(QString(
            "QPushButton { background-color: %1; color: %2; border: 1px solid %3; border-radius: 3px; padding: 1px 8px; font-size: 10px; font-weight: bold; }"
            "QPushButton:hover { border-color: %4; color: %4; }"
        ).arg(Theme::BG_PANEL_ALT, Theme::TEXT_SECONDARY, Theme::BORDER_INPUT, Theme::ACCENT_ZERO));

        hdr->addWidget(enable_chk);
        hdr->addStretch(1);
        hdr->addWidget(seg_frame);
        hdr->addWidget(synth_btn);
        vl->addLayout(hdr);

        // --- Collapsible Body ---
        body_w = new QWidget();
        body_w->setStyleSheet("background: transparent; border: none;");
        auto* body_l = new QVBoxLayout(body_w);
        body_l->setContentsMargins(0, 2, 0, 0);
        body_l->setSpacing(6);

        auto* hairline = new QFrame();
        hairline->setFixedHeight(1);
        hairline->setStyleSheet(QString("background-color: %1; border: none;").arg(Theme::BORDER_PANEL));
        body_l->addWidget(hairline);

        view_stack = new QStackedWidget();
        view_stack->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);

        // =====================================================================
        // Page 0: PID Gains (Kp, Ki, Kd) + Realizable Derivative Filter N
        // =====================================================================
        auto* pid_page = new QWidget();
        auto* pid_v = new QVBoxLayout(pid_page);
        pid_v->setContentsMargins(0, 0, 0, 0);
        pid_v->setSpacing(5);

        // Read-only protection banner when an arbitrary Lead/Lag compensator is active
        finite_pole_notice = new QFrame();
        finite_pole_notice->setStyleSheet(QString(
            "QFrame { background-color: %1; border: 1px solid %2; border-radius: 3px; }"
        ).arg(Theme::BG_INPUT, Theme::BORDER_INPUT));
        auto* fpn_l = new QHBoxLayout(finite_pole_notice);
        fpn_l->setContentsMargins(8, 5, 8, 5);
        fpn_l->setSpacing(8);
        auto* fpn_lbl = new QLabel("Active compensator uses finite poles/zeros (Lead/Lag). Edit in Pole-Zero view or reset to PID.");
        fpn_lbl->setWordWrap(true);
        fpn_lbl->setStyleSheet(QString("color: %1; font-size: 10px; border: none;").arg(Theme::TEXT_SECONDARY));
        auto* reset_pid_btn = makeActionBtn("Reset to PID", Theme::ACCENT_ZERO, Theme::BG_PANEL);
        reset_pid_btn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        fpn_l->addWidget(fpn_lbl, 1);
        fpn_l->addWidget(reset_pid_btn);
        finite_pole_notice->setVisible(false);
        pid_v->addWidget(finite_pole_notice);

        pid_controls_w = new QWidget();
        auto* pc_v = new QVBoxLayout(pid_controls_w);
        pc_v->setContentsMargins(0, 0, 0, 0);
        pc_v->setSpacing(5);

        // Quick zeroing presets: P / PI / PD / PID + Derivative Filter N toggle
        auto* top_tools = new QHBoxLayout();
        top_tools->setContentsMargins(0, 0, 0, 0);
        top_tools->setSpacing(4);
        auto* preset_lbl = new QLabel("Form:");
        preset_lbl->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
        top_tools->addWidget(preset_lbl);

        auto makePresetBtn = [&](const QString& txt, std::function<void()> fn) {
            auto* b = new QPushButton(txt);
            b->setCursor(Qt::PointingHandCursor);
            b->setFixedHeight(20);
            b->setStyleSheet(QString(
                "QPushButton { background-color: %1; color: %2; border: 1px solid %3; border-radius: 3px; padding: 0px 6px; font-family: Monospace; font-size: 10px; font-weight: bold; }"
                "QPushButton:hover { border-color: %4; color: %4; }"
            ).arg(Theme::BG_INPUT, Theme::TEXT_SECONDARY, Theme::BORDER_INPUT, Theme::ACCENT_ZERO));
            connect(b, &QPushButton::clicked, this, std::move(fn));
            top_tools->addWidget(b);
        };

        makePresetBtn("P", [this]() {
            setPidFields(std::max(0.1, currentKp()), 0.0, 0.0);
        });
        makePresetBtn("PI", [this]() {
            setPidFields(std::max(0.1, currentKp()), std::abs(currentKi()) > 1e-9 ? currentKi() : 1.0, 0.0);
        });
        makePresetBtn("PD", [this]() {
            setPidFields(std::max(0.1, currentKp()), 0.0, std::abs(currentKd()) > 1e-9 ? currentKd() : 0.25);
        });
        makePresetBtn("PID", [this]() {
            setPidFields(std::max(0.1, currentKp()),
                         std::abs(currentKi()) > 1e-9 ? currentKi() : 1.0,
                         std::abs(currentKd()) > 1e-9 ? currentKd() : 0.25);
        });

        top_tools->addStretch(1);

        deriv_filter_chk = new QCheckBox("Filter N:");
        deriv_filter_chk->setToolTip("Realizable derivative filter: Kd*N*s / (s + N) instead of improper ideal Kd*s");
        deriv_filter_chk->setStyleSheet(QString(
            "QCheckBox { color: %1; font-size: 10px; font-weight: bold; border: none; }"
        ).arg(Theme::TEXT_SECONDARY));
        n_filter_edit = makeDarkEntry("20.0", 48);
        n_filter_edit->setFixedHeight(22);
        n_filter_edit->setEnabled(false);

        top_tools->addWidget(deriv_filter_chk);
        top_tools->addWidget(n_filter_edit);
        pc_v->addLayout(top_tools);

        // Tabular 3-Row Gain Grid: Label | Slider | Monospace Entry
        auto* g_grid = new QGridLayout();
        g_grid->setContentsMargins(0, 0, 0, 0);
        g_grid->setHorizontalSpacing(8);
        g_grid->setVerticalSpacing(4);

        auto addGainRow = [&](int row, const QString& sym, const QString& init_v, QSlider*& sl, QLineEdit*& ed, double max_v) {
            auto* l = new QLabel(sym);
            l->setFixedWidth(26);
            l->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 11px; font-weight: bold; border: none;").arg(Theme::TEXT_SECONDARY));
            sl = new QSlider(Qt::Horizontal);
            sl->setRange(0, static_cast<int>(max_v * 100.0));
            ed = makeDarkEntry(init_v, 64);
            ed->setFixedHeight(22);
            g_grid->addWidget(l,  row, 0);
            g_grid->addWidget(sl, row, 1);
            g_grid->addWidget(ed, row, 2);
        };
        addGainRow(0, "Kp", "1.5",  kp_slider, kp_edit, 100.0);
        addGainRow(1, "Ki", "2.2",  ki_slider, ki_edit, 50.0);
        addGainRow(2, "Kd", "0.05", kd_slider, kd_edit, 20.0);
        g_grid->setColumnStretch(1, 1);
        pc_v->addLayout(g_grid);

        pid_v->addWidget(pid_controls_w);
        view_stack->addWidget(pid_page);

        // =====================================================================
        // Page 1: Pole-Zero / Rational Transfer Function Gc(s)
        // =====================================================================
        auto* tf_page = new QWidget();
        auto* tf_v = new QVBoxLayout(tf_page);
        tf_v->setContentsMargins(0, 0, 0, 0);
        tf_v->setSpacing(5);

        auto* p_grid = new QGridLayout();
        p_grid->setContentsMargins(0, 0, 0, 0);
        p_grid->setHorizontalSpacing(6);
        p_grid->setVerticalSpacing(4);

        auto mkFieldLbl = [](const QString& txt) {
            auto* l = new QLabel(txt);
            l->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_SECONDARY));
            return l;
        };

        c_num_edit = makeDarkEntry("1", 50);
        c_den_edit = makeDarkEntry("1", 50);
        kc_edit    = makeDarkEntry("1.0", 50);
        auto* solve_c_btn = makeActionBtn("Apply C(s)", Theme::TEXT_PRIMARY, Theme::BG_INPUT);
        solve_c_btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

        p_grid->addWidget(mkFieldLbl("Num_c:"), 0, 0); p_grid->addWidget(c_num_edit, 0, 1);
        p_grid->addWidget(mkFieldLbl("Den_c:"), 0, 2); p_grid->addWidget(c_den_edit, 0, 3);
        p_grid->addWidget(mkFieldLbl("Kc:"),    1, 0); p_grid->addWidget(kc_edit,    1, 1);
        p_grid->addWidget(solve_c_btn,          1, 2, 1, 2);
        p_grid->setColumnStretch(1, 1);
        p_grid->setColumnStretch(3, 1);
        tf_v->addLayout(p_grid);

        auto* cpz_row = new QHBoxLayout();
        cpz_row->setContentsMargins(0, 2, 0, 0);
        cpz_row->setSpacing(6);
        c_poles_card = new PoleZeroEditorCard("C(s) Poles (×)", Theme::ACCENT_POLE, -4.0);
        c_zeros_card = new PoleZeroEditorCard("C(s) Zeros (○)", Theme::ACCENT_PID,  -2.0);
        c_poles_card->peer_card = c_zeros_card;
        c_zeros_card->peer_card = c_poles_card;
        c_poles_card->syncHeightWithPeer();
        cpz_row->addWidget(c_poles_card, 1);
        cpz_row->addWidget(c_zeros_card, 1);
        tf_v->addLayout(cpz_row);

        view_stack->addWidget(tf_page);
        body_l->addWidget(view_stack);

        // Live Formula Preview Box
        c_math_w = new MathFormulaWidget("C(s) = 1", QColor(Theme::ACCENT_PID), QColor(Theme::BG_INPUT), 9);
        body_l->addWidget(c_math_w);

        body_w->setVisible(false);
        vl->addWidget(body_w);

        refreshModeButtonsStyle();

        // --- Signal Wiring ---
        connect(enable_chk, &QCheckBox::toggled, this, [this](bool en) {
            body_w->setVisible(en);
            updateGeometry();
            if (!updating) emitChanged();
        });

        connect(mode_pid_btn, &QPushButton::clicked, this, [this]() {
            if (active_mode == 0) return;
            active_mode = 0;
            view_stack->setCurrentIndex(0);
            refreshModeButtonsStyle();
            if (bound_model) {
                bound_model->ctrl_view_mode_s = 0;
                loadFromModelS(bound_model);
            }
        });

        connect(mode_tf_btn, &QPushButton::clicked, this, [this]() {
            if (active_mode == 1) return;
            active_mode = 1;
            view_stack->setCurrentIndex(1);
            refreshModeButtonsStyle();
            if (bound_model) {
                if (!bound_model->isFinitePoleCompensatorS()) {
                    bound_model->syncPidGainsToCompensator();
                }
                bound_model->ctrl_view_mode_s = 1;
                loadFromModelS(bound_model);
            }
        });

        connect(synth_btn, &QPushButton::clicked, this, [this]() {
            if (onOpenSynthesizer) onOpenSynthesizer();
        });

        connect(reset_pid_btn, &QPushButton::clicked, this, [this]() {
            if (!bound_model) return;
            bound_model->ctrl_view_mode_s = 0;
            bound_model->pid_use_deriv_filter_s = false;
            if (std::abs(bound_model->kp) < 1e-9 && std::abs(bound_model->ki) < 1e-9 && std::abs(bound_model->kd) < 1e-9) {
                bound_model->kp = 1.0;
            }
            bound_model->syncPidGainsToCompensator();
            loadFromModelS(bound_model);
            emitChanged();
        });

        auto bindPidSliderEdit = [this](QSlider* sl, QLineEdit* ed) {
            connect(sl, &QSlider::valueChanged, this, [this, ed](int v) {
                if (updating) return;
                updating = true;
                ed->setText(QString::number(v / 100.0, 'g', 4));
                updating = false;
                emitChanged();
            });
            connect(ed, &QLineEdit::editingFinished, this, [this, sl, ed]() {
                if (updating) return;
                double val = parseNumericInput(ed->text().toStdString(), 0.0);
                updating = true;
                if (val * 100.0 > sl->maximum()) sl->setMaximum(static_cast<int>(std::ceil(val * 125.0)));
                sl->setValue(static_cast<int>(std::round(std::max(0.0, val) * 100.0)));
                updating = false;
                emitChanged();
            });
        };
        bindPidSliderEdit(kp_slider, kp_edit);
        bindPidSliderEdit(ki_slider, ki_edit);
        bindPidSliderEdit(kd_slider, kd_edit);

        connect(deriv_filter_chk, &QCheckBox::toggled, this, [this](bool on) {
            n_filter_edit->setEnabled(on);
            if (!updating) emitChanged();
        });
        connect(n_filter_edit, &QLineEdit::editingFinished, this, [this]() {
            if (!updating) emitChanged();
        });

        auto onPolyEdited = [this]() {
            if (updating) return;
            updating = true;
            try {
                auto pn = parsePolynomialInput(c_num_edit->text().toStdString());
                auto pd = parsePolynomialInput(c_den_edit->text().toStdString());
                c_zeros_card->setValues(pn.roots);
                c_poles_card->setValues(pd.roots);
            } catch (...) {}
            updating = false;
            emitChanged();
        };
        connect(c_num_edit,  &QLineEdit::returnPressed,   this, onPolyEdited);
        connect(c_den_edit,  &QLineEdit::returnPressed,   this, onPolyEdited);
        connect(c_num_edit,  &QLineEdit::editingFinished, this, onPolyEdited);
        connect(c_den_edit,  &QLineEdit::editingFinished, this, onPolyEdited);
        connect(solve_c_btn, &QPushButton::clicked,       this, onPolyEdited);
        connect(kc_edit,     &QLineEdit::editingFinished, this, [this]() {
            if (!updating) emitChanged();
        });

        c_poles_card->onValuesChanged = [this]() {
            if (updating) return;
            updating = true;
            p_cards_authoritative = true;
            c_den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(c_poles_card->getValues(), "s")));
            updating = false;
            emitChanged();
            p_cards_authoritative = false;
        };
        c_zeros_card->onValuesChanged = [this]() {
            if (updating) return;
            updating = true;
            p_cards_authoritative = true;
            c_num_edit->setText(QString::fromStdString(formatPolynomialFromRoots(c_zeros_card->getValues(), "s")));
            updating = false;
            emitChanged();
            p_cards_authoritative = false;
        };
    }

    void setSynthesizerCallback(std::function<void()> cb) {
        onOpenSynthesizer = std::move(cb);
        synth_btn->setVisible(static_cast<bool>(onOpenSynthesizer));
    }

    void setMaxGainSlider(double max_k) {
        int mk = static_cast<int>(std::max(10.0, max_k) * 100.0);
        if (kp_slider) kp_slider->setMaximum(std::max(kp_slider->value(), mk));
    }

    double currentKp() const { return parseNumericInput(kp_edit->text().toStdString(), 0.0); }
    double currentKi() const { return parseNumericInput(ki_edit->text().toStdString(), 0.0); }
    double currentKd() const { return parseNumericInput(kd_edit->text().toStdString(), 0.0); }

    void setPidFields(double kp_v, double ki_v, double kd_v) {
        updating = true;
        kp_edit->setText(QString::fromStdString(PRECISION.fmt(kp_v)));
        ki_edit->setText(QString::fromStdString(PRECISION.fmt(ki_v)));
        kd_edit->setText(QString::fromStdString(PRECISION.fmt(kd_v)));
        kp_slider->setValue(static_cast<int>(std::round(std::max(0.0, kp_v) * 100.0)));
        ki_slider->setValue(static_cast<int>(std::round(std::max(0.0, ki_v) * 100.0)));
        kd_slider->setValue(static_cast<int>(std::round(std::max(0.0, kd_v) * 100.0)));
        updating = false;
        emitChanged();
    }

    void refreshModeButtonsStyle() {
        QString act_ss = QString(
            "QPushButton { background-color: %1; color: %2; border: none; border-radius: 2px; padding: 0px 8px; font-size: 10px; font-weight: bold; }"
        ).arg(Theme::BG_KEY_NUM, Theme::TEXT_PRIMARY);
        QString idle_ss = QString(
            "QPushButton { background-color: transparent; color: %1; border: none; border-radius: 2px; padding: 0px 8px; font-size: 10px; font-weight: bold; }"
            "QPushButton:hover { color: %2; }"
        ).arg(Theme::TEXT_MUTED, Theme::TEXT_SECONDARY);
        mode_pid_btn->setStyleSheet(active_mode == 0 ? act_ss : idle_ss);
        mode_tf_btn->setStyleSheet(active_mode == 1 ? act_ss : idle_ss);
    }

    void updateFormulaPreview(const SharedSystemModel* m) {
        if (!m || !c_math_w) return;
        if (!m->isControllerEnabledS()) {
            c_math_w->setLatex("C(s) = 1 \\quad (\\mathrm{Bypassed})");
            return;
        }
        auto [nc, dc] = m->activeControllerPolynomialsS();
        std::string rat_s = (dc.size() <= 1 && std::abs(dc.back().real() - 1.0) < 1e-9)
            ? formatComplexPolyDesc(nc, "s")
            : ("\\frac{" + formatComplexPolyDesc(nc, "s") + "}{" + formatComplexPolyDesc(dc, "s") + "}");

        if (active_mode == 0 && !m->isFinitePoleCompensatorS()) {
            std::string terms;
            auto appendTerm = [&](const std::string& t, bool neg) {
                if (terms.empty()) terms = (neg ? "-" : "") + t;
                else terms += (neg ? " - " : " + ") + t;
            };
            if (std::abs(m->kp) > 1e-12 || (std::abs(m->ki) <= 1e-12 && std::abs(m->kd) <= 1e-12)) {
                appendTerm(PRECISION.fmt(std::abs(m->kp)), m->kp < 0.0);
            }
            if (std::abs(m->ki) > 1e-12) {
                appendTerm("\\frac{" + PRECISION.fmt(std::abs(m->ki)) + "}{s}", m->ki < 0.0);
            }
            if (std::abs(m->kd) > 1e-12) {
                if (m->pid_use_deriv_filter_s) {
                    appendTerm("\\frac{" + PRECISION.fmt(std::abs(m->kd)) + " \\cdot " +
                               PRECISION.fmt(m->deriv_filter_n) + "s}{s + " + PRECISION.fmt(m->deriv_filter_n) + "}",
                               m->kd < 0.0);
                } else {
                    appendTerm(PRECISION.fmt(std::abs(m->kd)) + "s", m->kd < 0.0);
                }
            }
            c_math_w->setLatex(QString::fromStdString("C(s) = " + terms + " = " + rat_s));
        } else {
            c_math_w->setLatex(QString::fromStdString(
                formatTransferFunctionLatex(m->c_poles, m->c_zeros, m->c_gain, "s", "C")));
        }
    }

    void syncToModelS(SharedSystemModel* m) {
        if (!m) return;
        bound_model = m;
        m->setControllerEnabledS(enable_chk->isChecked());
        m->ctrl_view_mode_s = active_mode;

        if (active_mode == 0) {
            if (!m->isFinitePoleCompensatorS()) {
                m->kp = parseNumericInput(kp_edit->text().toStdString(), m->kp);
                m->ki = parseNumericInput(ki_edit->text().toStdString(), m->ki);
                m->kd = parseNumericInput(kd_edit->text().toStdString(), m->kd);
                m->pid_use_deriv_filter_s = deriv_filter_chk->isChecked();
                m->deriv_filter_n = std::max(0.1, parseNumericInput(n_filter_edit->text().toStdString(), 20.0));
                m->syncPidGainsToCompensator();
            }
        } else {
            m->c_num_str = c_num_edit->text().toStdString();
            m->c_den_str = c_den_edit->text().toStdString();
            double kc_box = parseNumericInput(kc_edit->text().toStdString(), 1.0);

            if (p_cards_authoritative) {
                m->c_poles = c_poles_card->getValues();
                m->c_zeros = c_zeros_card->getValues();
                m->c_gain  = kc_box;
            } else {
                try {
                    auto pn = parsePolynomialInput(m->c_num_str);
                    auto pd = parsePolynomialInput(m->c_den_str);
                    m->c_zeros = pn.roots;
                    m->c_poles = pd.roots;
                    double poly_ratio = (std::abs(pd.leading_gain) > 1e-14 && std::abs(pn.leading_gain) > 1e-14)
                        ? (pn.leading_gain / pd.leading_gain)
                        : 1.0;
                    m->c_gain = kc_box * poly_ratio;
                    m->c_num_str = formatPolynomialFromRoots(m->c_zeros, "s");
                    m->c_den_str = formatPolynomialFromRoots(m->c_poles, "s");
                } catch (...) {
                    m->c_poles = c_poles_card->getValues();
                    m->c_zeros = c_zeros_card->getValues();
                    m->c_gain  = kc_box;
                }
            }
            m->syncCompensatorToPidGains();
        }
        loadFromModelS(m);
    }

    void loadFromModelS(const SharedSystemModel* m) {
        if (!m) return;
        bound_model = const_cast<SharedSystemModel*>(m);
        updating = true;

        bool en = m->isControllerEnabledS();
        enable_chk->setChecked(en);
        body_w->setVisible(en);

        active_mode = std::clamp(m->ctrl_view_mode_s, 0, 1);
        view_stack->setCurrentIndex(active_mode);
        refreshModeButtonsStyle();

        bool finite_non_pid = m->isFinitePoleCompensatorS();
        finite_pole_notice->setVisible(finite_non_pid);
        pid_controls_w->setVisible(!finite_non_pid);

        kp_edit->setText(QString::fromStdString(PRECISION.fmt(m->kp)));
        ki_edit->setText(QString::fromStdString(PRECISION.fmt(m->ki)));
        kd_edit->setText(QString::fromStdString(PRECISION.fmt(m->kd)));

        int max_sl = static_cast<int>(std::max({100.0, m->max_k_slider, m->kp * 1.25}) * 100.0);
        kp_slider->setMaximum(max_sl);
        kp_slider->setValue(static_cast<int>(std::round(std::max(0.0, m->kp) * 100.0)));
        ki_slider->setMaximum(std::max(5000, static_cast<int>(std::ceil(m->ki * 125.0))));
        ki_slider->setValue(static_cast<int>(std::round(std::max(0.0, m->ki) * 100.0)));
        kd_slider->setMaximum(std::max(2000, static_cast<int>(std::ceil(m->kd * 125.0))));
        kd_slider->setValue(static_cast<int>(std::round(std::max(0.0, m->kd) * 100.0)));

        deriv_filter_chk->setChecked(m->pid_use_deriv_filter_s);
        n_filter_edit->setEnabled(m->pid_use_deriv_filter_s);
        n_filter_edit->setText(QString::fromStdString(PRECISION.fmt(m->deriv_filter_n)));

        c_poles_card->setValues(m->c_poles);
        c_zeros_card->setValues(m->c_zeros);
        c_num_edit->setText(QString::fromStdString(formatPolynomialFromRoots(m->c_zeros, "s")));
        c_den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(m->c_poles, "s")));
        kc_edit->setText(QString::fromStdString(PRECISION.fmt(m->c_gain)));

        updateFormulaPreview(m);
        updating = false;
    }

private:
    void emitChanged() {
        if (bound_model) syncToModelS(bound_model);
        if (onChanged) onChanged();
    }
};

using CompensatorConfigCard = UnifiedControllerCard;

// =============================================================================
// Unified Discrete-Time Series Controller Block: C(z) [PID Gains <-> Pole-Zero]
// Supports Backward-Euler & Tustin discretization, Filter N, and Import C(s)->C(z)
// =============================================================================
class UnifiedDiscreteControllerCard : public QFrame {
Q_OBJECT
public:
QCheckBox* enable_chk = nullptr;
QPushButton *mode_pid_btn = nullptr, *mode_tf_btn = nullptr, *import_cs_btn = nullptr;
QWidget *body_w = nullptr;
QStackedWidget *view_stack = nullptr;
// Page 0: Discrete PID Gains + Discretization Rule (Euler / Tustin) + Filter N
QFrame* custom_pz_notice = nullptr;
QWidget* pid_controls_w = nullptr;
QComboBox* rule_combo = nullptr;
QCheckBox* deriv_filter_chk = nullptr;
QLineEdit *kp_edit = nullptr, *ki_edit = nullptr, *kd_edit = nullptr, *n_filter_edit = nullptr;
QSlider *kp_slider = nullptr, *ki_slider = nullptr, *kd_slider = nullptr;

// Page 1: Pole-Zero C(z)
QLineEdit *cz_num_edit = nullptr, *cz_den_edit = nullptr, *kcz_edit = nullptr;
PoleZeroEditorCard *cz_poles_card = nullptr, *cz_zeros_card = nullptr;

MathFormulaWidget* cz_math_w = nullptr;

int active_mode = 0; // 0 = PID Gains, 1 = Pole-Zero C(z)
bool updating = false;
bool p_cards_authoritative = false;
SharedSystemModel* bound_model = nullptr;
std::function<void()> onChanged;

explicit UnifiedDiscreteControllerCard(QWidget* parent = nullptr) : QFrame(parent) {
    setStyleSheet(QString(
        "UnifiedDiscreteControllerCard { background-color: %1; border: none; border-bottom: 1px solid %2; border-radius: 0px; }"
    ).arg(Theme::BG_PANEL, Theme::BORDER_PANEL));

    auto* vl = new QVBoxLayout(this);
    vl->setContentsMargins(10, 7, 10, 7);
    vl->setSpacing(6);

    // Header Bar
    auto* hdr = new QHBoxLayout();
    hdr->setContentsMargins(0, 0, 0, 0);
    hdr->setSpacing(6);

    enable_chk = new QCheckBox("Controller C(z)");
    enable_chk->setChecked(false);
    enable_chk->setCursor(Qt::PointingHandCursor);
    enable_chk->setStyleSheet(QString(
        "QCheckBox { color: %1; font-weight: bold; font-size: 11px; border: none; spacing: 6px; }"
    ).arg(Theme::TEXT_PRIMARY));

    auto* seg_frame = new QFrame();
    seg_frame->setStyleSheet(QString(
        "QFrame { background-color: %1; border: 1px solid %2; border-radius: 3px; }"
    ).arg(Theme::BG_INPUT, Theme::BORDER_INPUT));
    auto* seg_l = new QHBoxLayout(seg_frame);
    seg_l->setContentsMargins(1, 1, 1, 1);
    seg_l->setSpacing(1);

    mode_pid_btn = new QPushButton("PID Gains");
    mode_tf_btn  = new QPushButton("Pole-Zero");
    for (auto* b : {mode_pid_btn, mode_tf_btn}) {
        b->setCursor(Qt::PointingHandCursor);
        b->setFixedHeight(20);
    }
    seg_l->addWidget(mode_pid_btn);
    seg_l->addWidget(mode_tf_btn);

    import_cs_btn = new QPushButton("Import C(s)");
    import_cs_btn->setCursor(Qt::PointingHandCursor);
    import_cs_btn->setFixedHeight(22);
    import_cs_btn->setToolTip("Discretize active s-domain Controller C(s) into C(z) using Tustin at current Ts");
    import_cs_btn->setStyleSheet(QString(
        "QPushButton { background-color: %1; color: %2; border: 1px solid %3; border-radius: 3px; padding: 1px 7px; font-size: 10px; font-weight: bold; }"
        "QPushButton:hover { border-color: %4; color: %4; }"
    ).arg(Theme::BG_PANEL_ALT, Theme::TEXT_SECONDARY, Theme::BORDER_INPUT, Theme::ACCENT_ASYMP));

    hdr->addWidget(enable_chk);
    hdr->addStretch(1);
    hdr->addWidget(seg_frame);
    hdr->addWidget(import_cs_btn);
    vl->addLayout(hdr);

    // Collapsible Body
    body_w = new QWidget();
    body_w->setStyleSheet("background: transparent; border: none;");
    auto* body_l = new QVBoxLayout(body_w);
    body_l->setContentsMargins(0, 2, 0, 0);
    body_l->setSpacing(6);

    auto* hairline = new QFrame();
    hairline->setFixedHeight(1);
    hairline->setStyleSheet(QString("background-color: %1; border: none;").arg(Theme::BORDER_PANEL));
    body_l->addWidget(hairline);

    view_stack = new QStackedWidget();
    view_stack->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);

    // Page 0: Discrete PID Gains
    auto* pid_page = new QWidget();
    auto* pid_v = new QVBoxLayout(pid_page);
    pid_v->setContentsMargins(0, 0, 0, 0);
    pid_v->setSpacing(5);

    custom_pz_notice = new QFrame();
    custom_pz_notice->setStyleSheet(QString(
        "QFrame { background-color: %1; border: 1px solid %2; border-radius: 3px; }"
    ).arg(Theme::BG_INPUT, Theme::BORDER_INPUT));
    auto* fpn_l = new QHBoxLayout(custom_pz_notice);
    fpn_l->setContentsMargins(8, 5, 8, 5);
    fpn_l->setSpacing(8);
    auto* fpn_lbl = new QLabel("Active C(z) uses custom z-poles/zeros (e.g. imported C(s) or digital lead/lag). Edit in Pole-Zero view or reset to PID.");
    fpn_lbl->setWordWrap(true);
    fpn_lbl->setStyleSheet(QString("color: %1; font-size: 10px; border: none;").arg(Theme::TEXT_SECONDARY));
    auto* reset_pid_btn = makeActionBtn("Reset to PID", Theme::ACCENT_ASYMP, Theme::BG_PANEL);
    reset_pid_btn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    fpn_l->addWidget(fpn_lbl, 1);
    fpn_l->addWidget(reset_pid_btn);
    custom_pz_notice->setVisible(false);
    pid_v->addWidget(custom_pz_notice);

    pid_controls_w = new QWidget();
    auto* pc_v = new QVBoxLayout(pid_controls_w);
    pc_v->setContentsMargins(0, 0, 0, 0);
    pc_v->setSpacing(5);

    auto* top_tools = new FlowLayout(nullptr, 0, 5, 4);
    auto makePresetBtn = [&](const QString& txt, std::function<void()> fn) {
        auto* b = new QPushButton(txt);
        b->setCursor(Qt::PointingHandCursor);
        b->setFixedHeight(20);
        b->setStyleSheet(QString(
            "QPushButton { background-color: %1; color: %2; border: 1px solid %3; border-radius: 3px; padding: 0px 6px; font-family: Monospace; font-size: 10px; font-weight: bold; }"
            "QPushButton:hover { border-color: %4; color: %4; }"
        ).arg(Theme::BG_INPUT, Theme::TEXT_SECONDARY, Theme::BORDER_INPUT, Theme::ACCENT_ASYMP));
        connect(b, &QPushButton::clicked, this, std::move(fn));
        top_tools->addWidget(b);
    };
    makePresetBtn("P",   [this]() { setPidFields(std::max(0.1, curKp()), 0.0, 0.0); });
    makePresetBtn("PI",  [this]() { setPidFields(std::max(0.1, curKp()), std::abs(curKi()) > 1e-9 ? curKi() : 0.5, 0.0); });
    makePresetBtn("PD",  [this]() { setPidFields(std::max(0.1, curKp()), 0.0, std::abs(curKd()) > 1e-9 ? curKd() : 0.02); });
    makePresetBtn("PID", [this]() {
        setPidFields(std::max(0.1, curKp()),
                     std::abs(curKi()) > 1e-9 ? curKi() : 0.5,
                     std::abs(curKd()) > 1e-9 ? curKd() : 0.02);
    });

    rule_combo = new QComboBox();
    rule_combo->addItems({"Euler", "Tustin"});
    rule_combo->setFixedHeight(20);
    rule_combo->setToolTip("Backward-Euler: pole at z=0 (no Nyquist ringing) | Tustin: trapezoidal s=(2/Ts)(z-1)/(z+1)");
    rule_combo->setStyleSheet(QString(
        "QComboBox { background-color: %1; color: %2; border: 1px solid %3; border-radius: 3px; padding: 0px 5px; font-size: 10px; font-weight: bold; }"
    ).arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY, Theme::BORDER_INPUT));
    top_tools->addWidget(rule_combo);

    deriv_filter_chk = new QCheckBox("Filter N:");
    deriv_filter_chk->setToolTip("Low-pass derivative filter (prevents z=-1 Nyquist ringing when using Tustin PD/PID)");
    deriv_filter_chk->setStyleSheet(QString("QCheckBox { color: %1; font-size: 10px; font-weight: bold; border: none; }").arg(Theme::TEXT_SECONDARY));
    n_filter_edit = makeDarkEntry("20.0", 44);
    n_filter_edit->setFixedHeight(20);
    n_filter_edit->setEnabled(false);
    top_tools->addWidget(deriv_filter_chk);
    top_tools->addWidget(n_filter_edit);
    pc_v->addLayout(top_tools);

    auto* g_grid = new QGridLayout();
    g_grid->setContentsMargins(0, 0, 0, 0);
    g_grid->setHorizontalSpacing(8);
    g_grid->setVerticalSpacing(4);
    auto addGainRow = [&](int row, const QString& sym, const QString& init_v, QSlider*& sl, QLineEdit*& ed, double max_v) {
        auto* l = new QLabel(sym);
        l->setFixedWidth(26);
        l->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 11px; font-weight: bold; border: none;").arg(Theme::TEXT_SECONDARY));
        sl = new QSlider(Qt::Horizontal);
        sl->setRange(0, static_cast<int>(max_v * 100.0));
        ed = makeDarkEntry(init_v, 64);
        ed->setFixedHeight(22);
        g_grid->addWidget(l,  row, 0);
        g_grid->addWidget(sl, row, 1);
        g_grid->addWidget(ed, row, 2);
    };
    addGainRow(0, "Kp", "1.0",  kp_slider, kp_edit, 25.0);
    addGainRow(1, "Ki", "0.5",  ki_slider, ki_edit, 25.0);
    addGainRow(2, "Kd", "0.02", kd_slider, kd_edit, 10.0);
    g_grid->setColumnStretch(1, 1);
    pc_v->addLayout(g_grid);

    pid_v->addWidget(pid_controls_w);
    view_stack->addWidget(pid_page);

    // Page 1: Pole-Zero C(z)
    auto* tf_page = new QWidget();
    auto* tf_v = new QVBoxLayout(tf_page);
    tf_v->setContentsMargins(0, 0, 0, 0);
    tf_v->setSpacing(5);

    auto* p_grid = new QGridLayout();
    p_grid->setContentsMargins(0, 0, 0, 0);
    p_grid->setHorizontalSpacing(6);
    p_grid->setVerticalSpacing(4);
    auto mkLbl = [](const QString& txt) {
        auto* l = new QLabel(txt);
        l->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_SECONDARY));
        return l;
    };
    cz_num_edit = makeDarkEntry("1", 50);
    cz_den_edit = makeDarkEntry("1", 50);
    kcz_edit    = makeDarkEntry("1.0", 50);
    auto* solve_cz_btn = makeActionBtn("Apply C(z)", Theme::TEXT_PRIMARY, Theme::BG_INPUT);
    solve_cz_btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    p_grid->addWidget(mkLbl("Num_c(z):"), 0, 0); p_grid->addWidget(cz_num_edit, 0, 1);
    p_grid->addWidget(mkLbl("Den_c(z):"), 0, 2); p_grid->addWidget(cz_den_edit, 0, 3);
    p_grid->addWidget(mkLbl("Gain Kc:"),  1, 0); p_grid->addWidget(kcz_edit,    1, 1);
    p_grid->addWidget(solve_cz_btn,       1, 2, 1, 2);
    p_grid->setColumnStretch(1, 1);
    p_grid->setColumnStretch(3, 1);
    tf_v->addLayout(p_grid);

    auto* cpz_row = new QHBoxLayout();
    cpz_row->setContentsMargins(0, 2, 0, 0);
    cpz_row->setSpacing(6);
    cz_poles_card = new PoleZeroEditorCard("C(z) z-Poles (×)", Theme::ACCENT_POLE, 0.5);
    cz_zeros_card = new PoleZeroEditorCard("C(z) z-Zeros (○)", Theme::ACCENT_PID,  0.8);
    cz_poles_card->peer_card = cz_zeros_card;
    cz_zeros_card->peer_card = cz_poles_card;
    cz_poles_card->syncHeightWithPeer();
    cpz_row->addWidget(cz_poles_card, 1);
    cpz_row->addWidget(cz_zeros_card, 1);
    tf_v->addLayout(cpz_row);

    view_stack->addWidget(tf_page);
    body_l->addWidget(view_stack);

    cz_math_w = new MathFormulaWidget("C(z) = 1", QColor(Theme::TEXT_PRIMARY), QColor(Theme::BG_INPUT), 9);
    body_l->addWidget(cz_math_w);

    body_w->setVisible(false);
    vl->addWidget(body_w);
    refreshModeButtonsStyle();

    // Connections
    connect(enable_chk, &QCheckBox::toggled, this, [this](bool en) {
        body_w->setVisible(en);
        updateGeometry();
        if (!updating) emitChanged();
    });

    connect(mode_pid_btn, &QPushButton::clicked, this, [this]() {
        if (active_mode == 0) return;
        active_mode = 0;
        view_stack->setCurrentIndex(0);
        refreshModeButtonsStyle();
        if (bound_model) {
            bound_model->ctrl_view_mode_z = 0;
            loadFromModelZ(bound_model);
        }
    });

    connect(mode_tf_btn, &QPushButton::clicked, this, [this]() {
        if (active_mode == 1) return;
        active_mode = 1;
        view_stack->setCurrentIndex(1);
        refreshModeButtonsStyle();
        if (bound_model) {
            if (!bound_model->isCustomPoleZeroCompensatorZ()) {
                bound_model->syncDiscretePidToCompensator();
            }
            bound_model->ctrl_view_mode_z = 1;
            loadFromModelZ(bound_model);
        }
    });

    connect(import_cs_btn, &QPushButton::clicked, this, [this]() {
        if (!bound_model) return;
        bound_model->importContinuousControllerToZ();
        loadFromModelZ(bound_model);
        if (onChanged) onChanged();
    });

    connect(reset_pid_btn, &QPushButton::clicked, this, [this]() {
        if (!bound_model) return;
        bound_model->ctrl_view_mode_z = 0;
        bound_model->syncDiscretePidToCompensator();
        loadFromModelZ(bound_model);
        if (onChanged) onChanged();
    });

    connect(rule_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        if (updating) return;
        // Auto-enable Filter N if switching to Tustin with active Kd so user doesn't hit z=-1 pole unexpectedly
        if (idx == 1 && std::abs(curKd()) > 1e-9 && !deriv_filter_chk->isChecked()) {
            updating = true;
            deriv_filter_chk->setChecked(true);
            n_filter_edit->setEnabled(true);
            updating = false;
        }
        emitChanged();
    });

    connect(deriv_filter_chk, &QCheckBox::toggled, this, [this](bool on) {
        n_filter_edit->setEnabled(on);
        if (!updating) emitChanged();
    });
    connect(n_filter_edit, &QLineEdit::editingFinished, this, [this]() {
        if (!updating) emitChanged();
    });

    auto bindSliderEdit = [this](QSlider* sl, QLineEdit* ed) {
        connect(sl, &QSlider::valueChanged, this, [this, ed](int v) {
            if (updating) return;
            updating = true;
            ed->setText(QString::number(v / 100.0, 'g', 4));
            updating = false;
            emitChanged();
        });
        connect(ed, &QLineEdit::editingFinished, this, [this, sl, ed]() {
            if (updating) return;
            double val = parseNumericInput(ed->text().toStdString(), 0.0);
            updating = true;
            if (val * 100.0 > sl->maximum()) sl->setMaximum(static_cast<int>(std::ceil(val * 125.0)));
            sl->setValue(static_cast<int>(std::round(std::max(0.0, val) * 100.0)));
            updating = false;
            emitChanged();
        });
    };
    bindSliderEdit(kp_slider, kp_edit);
    bindSliderEdit(ki_slider, ki_edit);
    bindSliderEdit(kd_slider, kd_edit);

    auto onPolyEdited = [this]() {
        if (updating) return;
        updating = true;
        try {
            auto pn = parsePolynomialInput(cz_num_edit->text().toStdString());
            auto pd = parsePolynomialInput(cz_den_edit->text().toStdString());
            cz_zeros_card->setValues(pn.roots);
            cz_poles_card->setValues(pd.roots);
        } catch (...) {}
        updating = false;
        emitChanged();
    };
    connect(cz_num_edit,  &QLineEdit::returnPressed,   this, onPolyEdited);
    connect(cz_den_edit,  &QLineEdit::returnPressed,   this, onPolyEdited);
    connect(cz_num_edit,  &QLineEdit::editingFinished, this, onPolyEdited);
    connect(cz_den_edit,  &QLineEdit::editingFinished, this, onPolyEdited);
    connect(solve_cz_btn, &QPushButton::clicked,       this, onPolyEdited);
    connect(kcz_edit,     &QLineEdit::editingFinished, this, [this]() {
        if (!updating) emitChanged();
    });

    cz_poles_card->onValuesChanged = [this]() {
        if (updating) return;
        updating = true;
        p_cards_authoritative = true;
        cz_den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(cz_poles_card->getValues(), "z")));
        updating = false;
        emitChanged();
        p_cards_authoritative = false;
    };
    cz_zeros_card->onValuesChanged = [this]() {
        if (updating) return;
        updating = true;
        p_cards_authoritative = true;
        cz_num_edit->setText(QString::fromStdString(formatPolynomialFromRoots(cz_zeros_card->getValues(), "z")));
        updating = false;
        emitChanged();
        p_cards_authoritative = false;
    };
}

double curKp() const { return parseNumericInput(kp_edit->text().toStdString(), 0.0); }
double curKi() const { return parseNumericInput(ki_edit->text().toStdString(), 0.0); }
double curKd() const { return parseNumericInput(kd_edit->text().toStdString(), 0.0); }

void setPidFields(double kp_v, double ki_v, double kd_v) {
    updating = true;
    kp_edit->setText(QString::fromStdString(PRECISION.fmt(kp_v)));
    ki_edit->setText(QString::fromStdString(PRECISION.fmt(ki_v)));
    kd_edit->setText(QString::fromStdString(PRECISION.fmt(kd_v)));
    kp_slider->setValue(static_cast<int>(std::round(std::max(0.0, kp_v) * 100.0)));
    ki_slider->setValue(static_cast<int>(std::round(std::max(0.0, ki_v) * 100.0)));
    kd_slider->setValue(static_cast<int>(std::round(std::max(0.0, kd_v) * 100.0)));
    updating = false;
    emitChanged();
}

void refreshModeButtonsStyle() {
    QString act_ss = QString(
        "QPushButton { background-color: %1; color: %2; border: none; border-radius: 2px; padding: 0px 8px; font-size: 10px; font-weight: bold; }"
    ).arg(Theme::BG_KEY_NUM, Theme::TEXT_PRIMARY);
    QString idle_ss = QString(
        "QPushButton { background-color: transparent; color: %1; border: none; border-radius: 2px; padding: 0px 8px; font-size: 10px; font-weight: bold; }"
        "QPushButton:hover { color: %2; }"
    ).arg(Theme::TEXT_MUTED, Theme::TEXT_SECONDARY);
    mode_pid_btn->setStyleSheet(active_mode == 0 ? act_ss : idle_ss);
    mode_tf_btn->setStyleSheet(active_mode == 1 ? act_ss : idle_ss);
}

void updateFormulaPreview(const SharedSystemModel* m) {
    if (!m || !cz_math_w) return;
    if (!m->isControllerEnabledZ()) {
        cz_math_w->setLatex("C(z) = 1 \\quad (\\mathrm{Bypassed})");
        return;
    }
    auto [nc, dc] = m->activeControllerPolynomialsZ();
    std::string rat_z = (dc.size() <= 1 && std::abs(dc.back().real() - 1.0) < 1e-9)
        ? formatComplexPolyDesc(nc, "z")
        : ("\\frac{" + formatComplexPolyDesc(nc, "z") + "}{" + formatComplexPolyDesc(dc, "z") + "}");
    if (active_mode == 0 && !m->isCustomPoleZeroCompensatorZ()) {
        std::string tag = (m->d_pid_method == 1) ? "\\mathrm{Tustin}" : "\\mathrm{Euler}";
        cz_math_w->setLatex(QString::fromStdString("C_{" + tag + "}(z) = " + rat_z));
    } else {
        cz_math_w->setLatex(QString::fromStdString(
            formatTransferFunctionLatex(m->cz_poles, m->cz_zeros, m->cz_gain, "z", "C")));
    }
}

void syncToModelZ(SharedSystemModel* m) {
    if (!m) return;
    bound_model = m;
    m->setControllerEnabledZ(enable_chk->isChecked());
    m->ctrl_view_mode_z = active_mode;

    if (active_mode == 0) {
        if (!m->isCustomPoleZeroCompensatorZ()) {
            m->d_kp = parseNumericInput(kp_edit->text().toStdString(), m->d_kp);
            m->d_ki = parseNumericInput(ki_edit->text().toStdString(), m->d_ki);
            m->d_kd = parseNumericInput(kd_edit->text().toStdString(), m->d_kd);
            m->d_pid_method = rule_combo->currentIndex();
            m->d_use_deriv_filter = deriv_filter_chk->isChecked();
            m->d_deriv_filter_n = std::max(0.1, parseNumericInput(n_filter_edit->text().toStdString(), 20.0));
            m->syncDiscretePidToCompensator();
        }
    } else {
        m->cz_num_str = cz_num_edit->text().toStdString();
        m->cz_den_str = cz_den_edit->text().toStdString();
        double kc_box = parseNumericInput(kcz_edit->text().toStdString(), 1.0);
        if (p_cards_authoritative) {
            m->cz_poles = cz_poles_card->getValues();
            m->cz_zeros = cz_zeros_card->getValues();
            m->cz_gain  = kc_box;
        } else {
            try {
                auto pn = parsePolynomialInput(m->cz_num_str);
                auto pd = parsePolynomialInput(m->cz_den_str);
                m->cz_zeros = pn.roots;
                m->cz_poles = pd.roots;
                double poly_ratio = (std::abs(pd.leading_gain) > 1e-14 && std::abs(pn.leading_gain) > 1e-14)
                    ? (pn.leading_gain / pd.leading_gain)
                    : 1.0;
                m->cz_gain = kc_box * poly_ratio;
                m->cz_num_str = formatPolynomialFromRoots(m->cz_zeros, "z");
                m->cz_den_str = formatPolynomialFromRoots(m->cz_poles, "z");
            } catch (...) {
                m->cz_poles = cz_poles_card->getValues();
                m->cz_zeros = cz_zeros_card->getValues();
                m->cz_gain  = kc_box;
            }
        }
        m->syncDiscreteCompensatorToPidGains();
    }
    loadFromModelZ(m);
}

void loadFromModelZ(const SharedSystemModel* m) {
    if (!m) return;
    bound_model = const_cast<SharedSystemModel*>(m);
    updating = true;

    bool en = m->isControllerEnabledZ();
    enable_chk->setChecked(en);
    body_w->setVisible(en);

    active_mode = std::clamp(m->ctrl_view_mode_z, 0, 1);
    view_stack->setCurrentIndex(active_mode);
    refreshModeButtonsStyle();

    bool custom_pz = m->isCustomPoleZeroCompensatorZ();
    custom_pz_notice->setVisible(custom_pz);
    pid_controls_w->setVisible(!custom_pz);

    rule_combo->setCurrentIndex(std::clamp(m->d_pid_method, 0, 1));
    deriv_filter_chk->setChecked(m->d_use_deriv_filter);
    n_filter_edit->setEnabled(m->d_use_deriv_filter);
    n_filter_edit->setText(QString::fromStdString(PRECISION.fmt(m->d_deriv_filter_n)));

    kp_edit->setText(QString::fromStdString(PRECISION.fmt(m->d_kp)));
    ki_edit->setText(QString::fromStdString(PRECISION.fmt(m->d_ki)));
    kd_edit->setText(QString::fromStdString(PRECISION.fmt(m->d_kd)));

    kp_slider->setMaximum(std::max(2500, static_cast<int>(std::ceil(m->d_kp * 125.0))));
    kp_slider->setValue(static_cast<int>(std::round(std::max(0.0, m->d_kp) * 100.0)));
    ki_slider->setMaximum(std::max(2500, static_cast<int>(std::ceil(m->d_ki * 125.0))));
    ki_slider->setValue(static_cast<int>(std::round(std::max(0.0, m->d_ki) * 100.0)));
    kd_slider->setMaximum(std::max(1000, static_cast<int>(std::ceil(m->d_kd * 125.0))));
    kd_slider->setValue(static_cast<int>(std::round(std::max(0.0, m->d_kd) * 100.0)));

    cz_poles_card->setValues(m->cz_poles);
    cz_zeros_card->setValues(m->cz_zeros);
    cz_num_edit->setText(QString::fromStdString(formatPolynomialFromRoots(m->cz_zeros, "z")));
    cz_den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(m->cz_poles, "z")));
    kcz_edit->setText(QString::fromStdString(PRECISION.fmt(m->cz_gain)));

    updateFormulaPreview(m);
    updating = false;
}
private:
    void emitChanged() {
        if (bound_model) syncToModelZ(bound_model);
        if (onChanged) onChanged();
    }
};

// =============================================================================
// Spec-Driven Keep (🔒) vs. Change (🔄) Parameter Matrix Engine & Dialog
// =============================================================================
struct ConstraintMatrixAnalysis {
    bool feasible = true;
    std::string controller_mode = "PD";
    std::string headline;
    std::string explanation;
    std::string formulas_latex;
    std::map<std::string, double> solved;
    std::map<std::string, std::string> notes;
    std::map<std::string, std::string> step_by_step_latex;
};

class ParameterMatrixEngine {
public:
    struct ParamMeta {
        std::string key;
        QString name;
        QString unit;
        QString desc;
    };

    static const std::vector<ParamMeta>& metaList() {
        static const std::vector<ParamMeta> m = {
            {"kp",          "Proportional Gain Kp",   "",      "Controller gain on current error e(t). Controls natural frequency ωn and step S.S.E."},
            {"kd",          "Derivative Gain Kd",     "",      "Controller gain on de(t)/dt. Adds damping σd = (a1 + K0·Kd)/2 without changing step S.S.E."},
            {"ki",          "Integral Gain Ki",       "",      "Controller gain on ∫e(t)dt. Adds pole at s=0 (Type +1), driving step S.S.E. to 0."},
            {"os_pct",      "Percent Overshoot %OS",  "%",     "%OS = 100·exp(-ζπ/√(1-ζ²)). Depends strictly on ζ."},
            {"zeta",        "Damping Ratio ζ",        "",      "Dimensionless damping ratio (0<ζ<1 underdamped, ζ=1 critically damped, ζ>1 overdamped)."},
            {"wn",          "Natural Frequency ωn",   "rad/s", "Undamped natural frequency |s_p| = √(σd² + ωd²)."},
            {"ts",          "Settling Time Ts (±2%)", "s",     "2% settling time: Ts = 4/(ζωn) = 4/σd."},
            {"tp",          "Peak Time Tp",           "s",     "Time to first peak: Tp = π/ωd = π/(ωn√(1-ζ²))."},
            {"tr",          "Rise Time Tr (10–90%)",  "s",     "10–90% rise time via Nise cubic polynomial in ζ divided by ωn."},
            {"sigma_d",     "Decay Rate σd = ζωn",    "s⁻¹",   "Real envelope attenuation rate |Re(s_p)| = ζωn = 4/Ts."},
            {"omega_d",     "Damped Freq ωd",         "rad/s", "Sinusoidal oscillation frequency |Im(s_p)| = ωn√(1-ζ²) = π/Tp."},
            {"ess",         "Absolute S.S.E. (e_ss)", "",      "Steady-state error |r_ss - y_ss| = M / (1 + Kp,pos)."},
            {"rel_err_pct", "Relative Error (%e_ss)", "%",     "Normalized steady-state error (e_ss / M) × 100%."}
        };
        return m;
    }

    static ConstraintMatrixAnalysis evaluate(
        const std::map<std::string, bool>& locked,
        const std::map<std::string, double>& in,
        const SharedSystemModel* model)
    {
        ConstraintMatrixAnalysis out;
        double m_amp = std::max(std::abs(model->input_magnitude), 1e-9);
        auto [num_g, den_g] = ComplexTransferFunctionSimulator::buildPlantPolynomials(model->poles, model->zeros, model->plant_gain);

        size_t n_poles = model->poles.size();
        double a1_ol = 1.0, a0_ol = 1.0, k0_ol = std::max(std::abs(num_g.back().real()), 1e-9);
        if (n_poles == 1) {
            a1_ol = 1.0;
            a0_ol = den_g[1].real();
        } else if (n_poles >= 2) {
            a1_ol = den_g[den_g.size() - 2].real();
            a0_ol = den_g.back().real();
        }

        int plant_integrators = 0;
        for (const auto& p : model->poles) if (std::abs(p) < 1e-7) ++plant_integrators;

        std::vector<std::string> conflicts;
        std::vector<std::string> formulas;

        auto isLk = [&](const std::string& k) { auto it = locked.find(k); return it != locked.end() && it->second; };
        auto getIn = [&](const std::string& k, double def) { auto it = in.find(k); return it != in.end() ? it->second : def; };

        // 1. Resolve zeta <-> os_pct
        std::optional<double> target_zeta;
        if (isLk("zeta") && isLk("os_pct")) {
            double z_in = std::max(0.0, getIn("zeta", 0.456));
            double os_in = std::max(0.0, getIn("os_pct", 20.0));
            double z_os = PRECISION.step(niseZetaFromOs(os_in));
            if (std::abs(z_in - z_os) > 0.015) {
                conflicts.push_back("• Conflict between Kept ζ (" + PRECISION.fmt(z_in) + ") and Kept %OS (" + PRECISION.fmt(os_in) + "%): Keeping %OS = " + PRECISION.fmt(os_in) + "% requires ζ = " + PRECISION.fmt(z_os) + ".");
            }
            target_zeta = z_os;
        } else if (isLk("os_pct")) {
            double os_in = std::max(0.0, getIn("os_pct", 20.0));
            target_zeta = PRECISION.step(niseZetaFromOs(os_in));
            out.notes["os_pct"] = "🔒 KEPT (Target Input)";
            out.notes["zeta"] = "🔄 Solved from %OS = " + PRECISION.fmt(os_in) + "%";
            std::string f = "\\zeta = \\frac{-\\ln(\\%OS/100)}{\\sqrt{\\pi^2 + \\ln^2(\\%OS/100)}} = \\frac{-\\ln(" + PRECISION.fmt(os_in / 100.0) + ")}{\\sqrt{\\pi^2 + \\ln^2(" + PRECISION.fmt(os_in / 100.0) + ")}} = " + PRECISION.fmt(*target_zeta);
            formulas.push_back(f);
            out.step_by_step_latex["zeta"] = f;
        } else if (isLk("zeta")) {
            target_zeta = PRECISION.step(std::max(0.0, getIn("zeta", 0.456)));
            out.notes["zeta"] = "🔒 KEPT (Target Input)";
            out.notes["os_pct"] = "🔄 Solved from ζ = " + PRECISION.fmt(*target_zeta);
        }

        // 2. Resolve sigma_d <-> ts
        std::optional<double> target_sigma_d;
        if (isLk("ts")) {
            double ts_in = std::max(1e-6, getIn("ts", 1.6));
            target_sigma_d = PRECISION.step(4.0 / ts_in);
            out.notes["ts"] = "🔒 KEPT (Target Input)";
            out.notes["sigma_d"] = "🔄 Solved from Ts (4/Ts)";
            std::string f = "\\sigma_d = \\frac{4}{T_s} = \\frac{4}{" + PRECISION.fmt(ts_in) + "} = " + PRECISION.fmt(*target_sigma_d) + "\\;\\mathrm{s}^{-1}";
            formulas.push_back(f);
            out.step_by_step_latex["sigma_d"] = f;
        } else if (isLk("sigma_d")) {
            target_sigma_d = PRECISION.step(std::max(1e-6, getIn("sigma_d", 2.5)));
            out.notes["sigma_d"] = "🔒 KEPT (Target Input)";
            out.notes["ts"] = "🔄 Solved from σd (4/σd)";
        }

        // 3. Resolve omega_d <-> tp
        std::optional<double> target_omega_d;
        if (isLk("tp")) {
            double tp_in = std::max(1e-6, getIn("tp", 0.64));
            target_omega_d = PRECISION.step(PI / tp_in);
            out.notes["tp"] = "🔒 KEPT (Target Input)";
            out.notes["omega_d"] = "🔄 Solved from Tp (π/Tp)";
            std::string f = "\\omega_d = \\frac{\\pi}{T_p} = \\frac{\\pi}{" + PRECISION.fmt(tp_in) + "} = " + PRECISION.fmt(*target_omega_d) + "\\;\\mathrm{rad/s}";
            formulas.push_back(f);
            out.step_by_step_latex["omega_d"] = f;
        } else if (isLk("omega_d")) {
            target_omega_d = PRECISION.step(std::max(1e-6, getIn("omega_d", 4.88)));
            out.notes["omega_d"] = "🔒 KEPT (Target Input)";
            out.notes["tp"] = "🔄 Solved from ωd (π/ωd)";
        }

        // 4. Resolve ess <-> rel_err_pct
        std::optional<double> target_ess;
        if (isLk("ess")) {
            target_ess = PRECISION.step(std::max(0.0, getIn("ess", 0.2)));
            out.notes["ess"] = "🔒 KEPT (Target Input)";
        } else if (isLk("rel_err_pct")) {
            double rel_in = std::max(0.0, getIn("rel_err_pct", 20.0));
            target_ess = PRECISION.step(m_amp * (rel_in / 100.0));
            out.notes["rel_err_pct"] = "🔒 KEPT (Target Input)";
        }

        std::optional<double> target_wn;
        if (isLk("wn")) {
            target_wn = PRECISION.step(std::max(1e-4, getIn("wn", 5.48)));
            out.notes["wn"] = "🔒 KEPT (Target Input)";
        }
        std::optional<double> target_tr;
        if (isLk("tr")) {
            target_tr = PRECISION.step(std::max(1e-4, getIn("tr", 0.34)));
            out.notes["tr"] = "🔒 KEPT (Target Input)";
        }

        auto resolveZetaWn = [&]() -> std::pair<double, double> {
            if (target_zeta && target_wn) return {*target_zeta, *target_wn};
            if (target_zeta && target_sigma_d) {
                double w = PRECISION.step(*target_sigma_d / std::max(*target_zeta, 1e-5));
                out.step_by_step_latex["wn"] = "\\omega_n = \\frac{\\sigma_d}{\\zeta} = \\frac{" + PRECISION.fmt(*target_sigma_d) + "}{" + PRECISION.fmt(*target_zeta) + "} = " + PRECISION.fmt(w) + "\\;\\mathrm{rad/s}";
                return {*target_zeta, w};
            }
            if (target_zeta && target_omega_d) {
                double sq = std::sqrt(std::max(1e-6, 1.0 - (*target_zeta) * (*target_zeta)));
                double w = PRECISION.step(*target_omega_d / sq);
                out.step_by_step_latex["wn"] = "\\omega_n = \\frac{\\omega_d}{\\sqrt{1-\\zeta^2}} = \\frac{" + PRECISION.fmt(*target_omega_d) + "}{\\sqrt{1-" + PRECISION.fmt(*target_zeta) + "^2}} = " + PRECISION.fmt(w) + "\\;\\mathrm{rad/s}";
                return {*target_zeta, w};
            }
            if (target_zeta && target_tr) {
                double wn_tr = PRECISION.step(niseNormalizedTrFromZeta(*target_zeta));
                double w = PRECISION.step(wn_tr / std::max(*target_tr, 1e-6));
                out.step_by_step_latex["wn"] = "\\omega_n = \\frac{f(\\zeta)}{T_r} = \\frac{" + PRECISION.fmt(wn_tr) + "}{" + PRECISION.fmt(*target_tr) + "} = " + PRECISION.fmt(w) + "\\;\\mathrm{rad/s}";
                return {*target_zeta, w};
            }
            if (target_sigma_d && target_omega_d) {
                double w = PRECISION.step(std::hypot(*target_sigma_d, *target_omega_d));
                double z = PRECISION.step(*target_sigma_d / std::max(w, 1e-6));
                out.step_by_step_latex["wn"] = "\\omega_n = \\sqrt{\\sigma_d^2 + \\omega_d^2} = \\sqrt{" + PRECISION.fmt(*target_sigma_d) + "^2 + " + PRECISION.fmt(*target_omega_d) + "^2} = " + PRECISION.fmt(w) + "\\;\\mathrm{rad/s}";
                out.step_by_step_latex["zeta"] = "\\zeta = \\frac{\\sigma_d}{\\omega_n} = \\frac{" + PRECISION.fmt(*target_sigma_d) + "}{" + PRECISION.fmt(w) + "} = " + PRECISION.fmt(z);
                return {z, w};
            }
            return {target_zeta.value_or(0.456), target_wn.value_or(5.48)};
        };

        bool kp_lk = isLk("kp"), kd_lk = isLk("kd"), ki_lk = isLk("ki");
        double kp_in = getIn("kp", model->kp);
        double kd_in = getIn("kd", model->kd);
        double ki_in = getIn("ki", model->ki);

        if (kp_lk) out.notes["kp"] = "🔒 KEPT (Kp = " + PRECISION.fmt(kp_in) + ")";
        if (kd_lk) out.notes["kd"] = "🔒 KEPT (Kd = " + PRECISION.fmt(kd_in) + ")";
        if (ki_lk) out.notes["ki"] = "🔒 KEPT (Ki = " + PRECISION.fmt(ki_in) + ")";

        std::vector<std::string> free_g;
        if (!kp_lk) free_g.push_back("kp");
        if (!kd_lk) free_g.push_back("kd");
        if (!ki_lk) free_g.push_back("ki");

        bool has_i = (!ki_lk) || (std::abs(ki_in) > 1e-7);
        bool has_d = (!kd_lk) || (std::abs(kd_in) > 1e-7);
        out.controller_mode = (has_i && has_d) ? "PID" : (has_i ? "PI" : (has_d ? "PD" : "P"));

        double kp_out = kp_in, kd_out = kd_in, ki_out = ki_in;
        double zeta_out = target_zeta.value_or(0.456);
        double wn_out = target_wn.value_or(5.48);

        if (free_g == std::vector<std::string>{"kd"}) {
            wn_out = PRECISION.step(std::sqrt(std::max(1e-9, a0_ol + k0_ol * kp_out)));
            out.step_by_step_latex["wn"] = "\\omega_n = \\sqrt{a_0 + K_0 K_p} = \\sqrt{" + PRECISION.fmt(a0_ol) + " + " + PRECISION.fmt(k0_ol) + "(" + PRECISION.fmt(kp_out) + ")} = " + PRECISION.fmt(wn_out) + "\\;\\mathrm{rad/s}";
            if (target_zeta) {
                zeta_out = *target_zeta;
                kd_out = PRECISION.step((2.0 * zeta_out * wn_out - a1_ol) / k0_ol);
                out.step_by_step_latex["kd"] = "K_d = \\frac{2\\zeta\\omega_n - a_1}{K_0} = \\frac{2(" + PRECISION.fmt(zeta_out) + ")(" + PRECISION.fmt(wn_out) + ") - " + PRECISION.fmt(a1_ol) + "}{" + PRECISION.fmt(k0_ol) + "} = " + PRECISION.fmt(kd_out);
            } else if (target_sigma_d) {
                kd_out = PRECISION.step((2.0 * (*target_sigma_d) - a1_ol) / k0_ol);
                out.step_by_step_latex["kd"] = "K_d = \\frac{2\\sigma_d - a_1}{K_0} = \\frac{2(" + PRECISION.fmt(*target_sigma_d) + ") - " + PRECISION.fmt(a1_ol) + "}{" + PRECISION.fmt(k0_ol) + "} = " + PRECISION.fmt(kd_out);
            } else if (target_omega_d) {
                double sig_req = std::sqrt(std::max(0.0, wn_out * wn_out - (*target_omega_d) * (*target_omega_d)));
                kd_out = PRECISION.step((2.0 * sig_req - a1_ol) / k0_ol);
                out.step_by_step_latex["kd"] = "\\sigma_d = \\sqrt{\\omega_n^2 - \\omega_d^2} = " + PRECISION.fmt(sig_req) + " \\;\\Rightarrow\\; K_d = \\frac{2\\sigma_d - a_1}{K_0} = " + PRECISION.fmt(kd_out);
            }
            zeta_out = PRECISION.step((a1_ol + k0_ol * kd_out) / (2.0 * wn_out));
            out.notes["kd"] = "🔄 Solved with Kept Kp=" + PRECISION.fmt(kp_out);
            formulas.push_back(out.step_by_step_latex["kd"]);
        } else if (free_g == std::vector<std::string>{"kp"}) {
            double eff_a1 = PRECISION.step(a1_ol + k0_ol * kd_out);
            double sig_fixed = PRECISION.step(eff_a1 / 2.0);
            if (target_sigma_d && std::abs(*target_sigma_d - sig_fixed) > 0.05 * std::max(1.0, sig_fixed)) {
                conflicts.push_back("• Since Kd is KEPT at " + PRECISION.fmt(kd_out) + ", σd = (a1 + K0·Kd)/2 is locked at " +
                                    PRECISION.fmt(sig_fixed) + " s⁻¹ (Ts = " + PRECISION.fmt(4.0 / sig_fixed) + "s). Switch Kd to 🔄 CHANGE to modify Ts!");
            }
            if (target_zeta && *target_zeta > 1e-5) {
                wn_out = PRECISION.step(eff_a1 / (2.0 * (*target_zeta)));
                kp_out = PRECISION.step((wn_out * wn_out - a0_ol) / k0_ol);
                out.step_by_step_latex["wn"] = "\\omega_n = \\frac{a_1 + K_0 K_d}{2\\zeta} = \\frac{" + PRECISION.fmt(eff_a1) + "}{2(" + PRECISION.fmt(*target_zeta) + ")} = " + PRECISION.fmt(wn_out) + "\\;\\mathrm{rad/s}";
                out.step_by_step_latex["kp"] = "K_p = \\frac{\\omega_n^2 - a_0}{K_0} = \\frac{" + PRECISION.fmt(wn_out) + "^2 - " + PRECISION.fmt(a0_ol) + "}{" + PRECISION.fmt(k0_ol) + "} = " + PRECISION.fmt(kp_out);
                formulas.push_back(out.step_by_step_latex["kp"]);
            } else if (target_ess && *target_ess > 1e-7 && plant_integrators == 0) {
                kp_out = PRECISION.step((a0_ol / k0_ol) * (m_amp / (*target_ess) - 1.0));
                out.step_by_step_latex["kp"] = "K_p = \\frac{a_0}{K_0}\\left(\\frac{M}{e_{\\mathrm{ss}}} - 1\\right) = \\frac{" + PRECISION.fmt(a0_ol) + "}{" + PRECISION.fmt(k0_ol) + "}\\left(\\frac{" + PRECISION.fmt(m_amp) + "}{" + PRECISION.fmt(*target_ess) + "} - 1\\right) = " + PRECISION.fmt(kp_out);
                formulas.push_back(out.step_by_step_latex["kp"]);
            } else if (target_omega_d) {
                wn_out = PRECISION.step(std::hypot(sig_fixed, *target_omega_d));
                kp_out = PRECISION.step((wn_out * wn_out - a0_ol) / k0_ol);
                out.step_by_step_latex["wn"] = "\\omega_n = \\sqrt{\\sigma_d^2 + \\omega_d^2} = \\sqrt{" + PRECISION.fmt(sig_fixed) + "^2 + " + PRECISION.fmt(*target_omega_d) + "^2} = " + PRECISION.fmt(wn_out);
                out.step_by_step_latex["kp"] = "K_p = \\frac{\\omega_n^2 - a_0}{K_0} = \\frac{" + PRECISION.fmt(wn_out) + "^2 - " + PRECISION.fmt(a0_ol) + "}{" + PRECISION.fmt(k0_ol) + "} = " + PRECISION.fmt(kp_out);
                formulas.push_back(out.step_by_step_latex["kp"]);
            } else if (target_wn) {
                wn_out = *target_wn;
                kp_out = PRECISION.step((wn_out * wn_out - a0_ol) / k0_ol);
                out.step_by_step_latex["kp"] = "K_p = \\frac{\\omega_n^2 - a_0}{K_0} = \\frac{" + PRECISION.fmt(wn_out) + "^2 - " + PRECISION.fmt(a0_ol) + "}{" + PRECISION.fmt(k0_ol) + "} = " + PRECISION.fmt(kp_out);
            }
            wn_out = PRECISION.step(std::sqrt(std::max(1e-9, a0_ol + k0_ol * kp_out)));
            zeta_out = PRECISION.step(eff_a1 / (2.0 * wn_out));
            out.notes["kp"] = "🔄 Solved with Kept Kd=" + PRECISION.fmt(kd_out);
        } else if (free_g == std::vector<std::string>{"ki"}) {
            double two_zw = PRECISION.step(a0_ol + k0_ol * kp_out);
            zeta_out = target_zeta.value_or(0.456);
            wn_out = PRECISION.step(two_zw / (2.0 * std::max(zeta_out, 1e-5)));
            ki_out = PRECISION.step((wn_out * wn_out) / k0_ol);
            out.notes["ki"] = "🔄 Solved with Kept Kp=" + PRECISION.fmt(kp_out);
            out.step_by_step_latex["wn"] = "\\omega_n = \\frac{a_0 + K_0 K_p}{2\\zeta} = \\frac{" + PRECISION.fmt(two_zw) + "}{2(" + PRECISION.fmt(zeta_out) + ")} = " + PRECISION.fmt(wn_out);
            out.step_by_step_latex["ki"] = "K_i = \\frac{\\omega_n^2}{K_0} = \\frac{" + PRECISION.fmt(wn_out) + "^2}{" + PRECISION.fmt(k0_ol) + "} = " + PRECISION.fmt(ki_out);
            formulas.push_back(out.step_by_step_latex["ki"]);
        } else if (!kp_lk && !kd_lk && ki_lk) {
            std::tie(zeta_out, wn_out) = resolveZetaWn();
            if (target_ess && *target_ess > 1e-7 && plant_integrators == 0) {
                kp_out = PRECISION.step((a0_ol / k0_ol) * (m_amp / (*target_ess) - 1.0));
                wn_out = PRECISION.step(std::sqrt(std::max(1e-9, a0_ol + k0_ol * kp_out)));
                out.step_by_step_latex["kp"] = "K_p = \\frac{a_0}{K_0}\\left(\\frac{M}{e_{\\mathrm{ss}}} - 1\\right) = " + PRECISION.fmt(kp_out);
            } else {
                kp_out = PRECISION.step((wn_out * wn_out - a0_ol) / k0_ol);
                out.step_by_step_latex["kp"] = "K_p = \\frac{\\omega_n^2 - a_0}{K_0} = \\frac{" + PRECISION.fmt(wn_out) + "^2 - " + PRECISION.fmt(a0_ol) + "}{" + PRECISION.fmt(k0_ol) + "} = " + PRECISION.fmt(kp_out);
            }
            kd_out = PRECISION.step((2.0 * zeta_out * wn_out - a1_ol) / k0_ol);
            out.step_by_step_latex["kd"] = "K_d = \\frac{2\\zeta\\omega_n - a_1}{K_0} = \\frac{2(" + PRECISION.fmt(zeta_out) + ")(" + PRECISION.fmt(wn_out) + ") - " + PRECISION.fmt(a1_ol) + "}{" + PRECISION.fmt(k0_ol) + "} = " + PRECISION.fmt(kd_out);
            out.notes["kp"] = "🔄 Solved from (ζ, ωn)";
            out.notes["kd"] = "🔄 Solved from (ζ, ωn)";
            formulas.push_back(out.step_by_step_latex["kp"] + ", \\quad " + out.step_by_step_latex["kd"]);
        } else {
            std::tie(zeta_out, wn_out) = resolveZetaWn();
            double sig_d = std::max(zeta_out * wn_out, 0.2 * wn_out);
            double p3 = 5.0 * sig_d;
            if (!kd_lk) {
                kd_out = PRECISION.step((2.0 * zeta_out * wn_out + p3 - a1_ol) / k0_ol);
                out.step_by_step_latex["kd"] = "K_d = \\frac{2\\zeta\\omega_n + p_3 - a_1}{K_0} = \\frac{2(" + PRECISION.fmt(zeta_out) + ")(" + PRECISION.fmt(wn_out) + ") + " + PRECISION.fmt(p3) + " - " + PRECISION.fmt(a1_ol) + "}{" + PRECISION.fmt(k0_ol) + "} = " + PRECISION.fmt(kd_out);
            }
            if (!kp_lk) {
                kp_out = PRECISION.step((wn_out * wn_out + 2.0 * zeta_out * wn_out * p3 - a0_ol) / k0_ol);
                out.step_by_step_latex["kp"] = "K_p = \\frac{\\omega_n^2 + 2\\zeta\\omega_n p_3 - a_0}{K_0} = " + PRECISION.fmt(kp_out);
            }
            if (!ki_lk) {
                ki_out = PRECISION.step((wn_out * wn_out * p3) / k0_ol);
                out.step_by_step_latex["ki"] = "K_i = \\frac{\\omega_n^2 p_3}{K_0} = \\frac{" + PRECISION.fmt(wn_out) + "^2 (" + PRECISION.fmt(p3) + ")}{" + PRECISION.fmt(k0_ol) + "} = " + PRECISION.fmt(ki_out);
            }
            formulas.push_back("p_3 = 5\\sigma_d = " + PRECISION.fmt(p3) + " \\Rightarrow K_p = " + PRECISION.fmt(kp_out) + ", \\; K_i = " + PRECISION.fmt(ki_out) + ", \\; K_d = " + PRECISION.fmt(kd_out));
        }

        double sig_res = PRECISION.step(zeta_out * wn_out);
        double wd_res  = (zeta_out < 1.0) ? PRECISION.step(wn_out * std::sqrt(std::max(0.0, 1.0 - zeta_out * zeta_out))) : 0.0;
        double os_res  = (zeta_out < 1.0) ? PRECISION.step(niseOsFromZeta(zeta_out)) : 0.0;
        double ts_res  = (sig_res > 1e-9) ? PRECISION.step(4.0 / sig_res) : std::numeric_limits<double>::infinity();
        double tp_res  = (wd_res > 1e-9)  ? PRECISION.step(PI / wd_res)   : std::numeric_limits<double>::infinity();
        double tr_res  = PRECISION.step(niseTrFromZetaWn(std::clamp(zeta_out, 0.0, 1.2), wn_out));

        double ess_res = 0.0, rel_res = 0.0;
        if (std::abs(ki_out) <= 1e-9 && plant_integrators == 0) {
            double kp_pos = kp_out * (k0_ol / std::max(a0_ol, 1e-12));
            ess_res = PRECISION.step(m_amp / std::max(1.0 + kp_pos, 1e-9));
            rel_res = PRECISION.step((ess_res / m_amp) * 100.0);
            if (!out.step_by_step_latex.count("ess")) {
                out.step_by_step_latex["ess"] = "e_{\\mathrm{ss}} = \\frac{M}{1 + K_{p,\\mathrm{pos}}} = \\frac{" + PRECISION.fmt(m_amp) + "}{1 + " + PRECISION.fmt(kp_pos) + "} = " + PRECISION.fmt(ess_res);
            }
            if (!out.step_by_step_latex.count("rel_err_pct")) {
                out.step_by_step_latex["rel_err_pct"] = "\\%e_{\\mathrm{ss}} = \\frac{e_{\\mathrm{ss}}}{M}\\times 100\\% = \\frac{" + PRECISION.fmt(ess_res) + "}{" + PRECISION.fmt(m_amp) + "}\\times 100\\% = " + PRECISION.fmt(rel_res) + "\\%";
            }
        } else {
            out.step_by_step_latex["ess"] = "e_{\\mathrm{ss}} = 0 \\quad (\\text{System Type } \\ge 1 \\text{ with Integral Action})";
            out.step_by_step_latex["rel_err_pct"] = "\\%e_{\\mathrm{ss}} = 0\\% \\quad (\\text{Zero Steady-State Error})";
        }

        if (!out.step_by_step_latex.count("os_pct")) {
            out.step_by_step_latex["os_pct"] = "\\%OS = 100 \\cdot e^{-\\zeta\\pi / \\sqrt{1-\\zeta^2}} = 100 \\cdot e^{-(" + PRECISION.fmt(zeta_out) + ")\\pi / \\sqrt{1-" + PRECISION.fmt(zeta_out) + "^2}} = " + PRECISION.fmt(os_res) + "\\%";
        }
        if (!out.step_by_step_latex.count("zeta")) {
            out.step_by_step_latex["zeta"] = "\\zeta = \\frac{\\sigma_d}{\\omega_n} = \\frac{" + PRECISION.fmt(sig_res) + "}{" + PRECISION.fmt(wn_out) + "} = " + PRECISION.fmt(zeta_out);
        }
        if (!out.step_by_step_latex.count("wn")) {
            out.step_by_step_latex["wn"] = "\\omega_n = \\sqrt{a_0 + K_0 K_p} = \\sqrt{" + PRECISION.fmt(a0_ol) + " + " + PRECISION.fmt(k0_ol) + "(" + PRECISION.fmt(kp_out) + ")} = " + PRECISION.fmt(wn_out) + "\\;\\mathrm{rad/s}";
        }
        if (!out.step_by_step_latex.count("sigma_d")) {
            out.step_by_step_latex["sigma_d"] = "\\sigma_d = \\zeta \\omega_n = (" + PRECISION.fmt(zeta_out) + ")(" + PRECISION.fmt(wn_out) + ") = " + PRECISION.fmt(sig_res) + "\\;\\mathrm{s}^{-1}";
        }
        if (!out.step_by_step_latex.count("omega_d")) {
            out.step_by_step_latex["omega_d"] = "\\omega_d = \\omega_n \\sqrt{1 - \\zeta^2} = " + PRECISION.fmt(wn_out) + "\\sqrt{1 - " + PRECISION.fmt(zeta_out) + "^2} = " + PRECISION.fmt(wd_res) + "\\;\\mathrm{rad/s}";
        }
        if (!out.step_by_step_latex.count("ts")) {
            out.step_by_step_latex["ts"] = "T_s = \\frac{4}{\\zeta \\omega_n} = \\frac{4}{" + PRECISION.fmt(sig_res) + "} = " + PRECISION.fmt(ts_res) + "\\;\\mathrm{s}";
        }
        if (!out.step_by_step_latex.count("tp")) {
            out.step_by_step_latex["tp"] = "T_p = \\frac{\\pi}{\\omega_d} = \\frac{\\pi}{" + PRECISION.fmt(wd_res) + "} = " + PRECISION.fmt(tp_res) + "\\;\\mathrm{s}";
        }
        if (!out.step_by_step_latex.count("tr")) {
            double norm_tr = PRECISION.step(niseNormalizedTrFromZeta(std::clamp(zeta_out, 0.0, 1.2)));
            out.step_by_step_latex["tr"] = "T_r = \\frac{2.16\\zeta^3 - 0.40\\zeta^2 + 1.04\\zeta + 1.12}{\\omega_n} = \\frac{" + PRECISION.fmt(norm_tr) + "}{" + PRECISION.fmt(wn_out) + "} = " + PRECISION.fmt(tr_res) + "\\;\\mathrm{s}";
        }

        out.solved = {
            {"kp", kp_out}, {"kd", kd_out}, {"ki", ki_out},
            {"os_pct", os_res}, {"zeta", zeta_out}, {"wn", wn_out},
            {"ts", ts_res}, {"tp", tp_res}, {"tr", tr_res},
            {"sigma_d", sig_res}, {"omega_d", wd_res},
            {"ess", ess_res}, {"rel_err_pct", rel_res}
        };
        for (const auto& m : metaList()) {
            if (!out.notes.count(m.key)) out.notes[m.key] = "🔄 Changed (Computed from Kept Specs)";
        }

        out.feasible = conflicts.empty();
        out.headline = out.feasible
            ? ("✔ POSSIBLE & SOLVED (" + out.controller_mode + "-Control):  Kp=" + PRECISION.fmt(kp_out) +
               ", Kd=" + PRECISION.fmt(kd_out) + ", Ki=" + PRECISION.fmt(ki_out) +
               "  •  %OS=" + PRECISION.fmt(os_res) + "%, Ts=" + PRECISION.fmt(ts_res) + "s, S.S.E.=" + PRECISION.fmt(ess_res))
            : ("✖ CONFLICT DETECTED (" + out.controller_mode + "-Control)");

        out.explanation.clear();
        for (const auto& c : conflicts) out.explanation += (out.explanation.empty() ? "" : "\n") + c;
        if (out.explanation.empty()) {
            out.explanation = "All 🔄 CHANGE parameters have been solved from your 🔒 KEEP specifications. Click '▶ Show Calc' on any changed row to inspect its derivation.";
        }

        out.formulas_latex.clear();
        for (size_t i = 0; i < formulas.size(); ++i) {
            out.formulas_latex += (i ? " \\quad | \\quad " : "") + formulas[i];
        }
        if (out.formulas_latex.empty()) {
            out.formulas_latex = "\\zeta = " + PRECISION.fmt(zeta_out) + ", \\; \\omega_n = " + PRECISION.fmt(wn_out) +
                                 ", \\; K_p = " + PRECISION.fmt(kp_out) + ", \\; K_d = " + PRECISION.fmt(kd_out);
        }
        return out;
    }
};

// =============================================================================
// Lead / Lag / PD / PI Root Locus Compensator Synthesis Result
// =============================================================================
struct RootLocusCompensatorResult {
    bool valid = false;
    std::string comp_type = "Lead"; // "Lead", "PD", "Lag", "PI"
    int stages = 1; // 1 = single-stage, 2 = cascaded double lead
    std::string method_name;
    Complex s_target{-2.0, 2.0};
    double angle_def_deg = 0.0;
    bool has_zero = true;
    bool has_pole = true;
    double z_c = 2.0; // Compensator zero at s = -z_c (so z_c > 0 is LHP)
    double p_c = 5.0; // Compensator pole at s = -p_c (so p_c > 0 is LHP)
    double k_c = 1.0; // Required loop gain at s_target
    std::string gc_latex;
    std::string steps_latex;
    std::string summary_text;
};

class DesignParametersDialog : public QDialog {
    Q_OBJECT
public:
    SharedSystemModel* model;
    std::map<std::string, bool>* lock_map;
    std::map<std::string, double>* input_map;
    std::function<void(const ConstraintMatrixAnalysis&)> onApplyDesign;
    std::function<void(double)> onMaxKChanged;
    std::function<void(const RootLocusCompensatorResult&)> onApplyCompensator;
    std::function<void()> onRestoreUncompensated;

    QStackedWidget* sub_stack;
    QPushButton *tab_btn_fb, *tab_btn_synth, *tab_btn_comp;
    QLabel* top_subtitle_lbl;

    // Page 1: Feedback H(s) & Resulting T(s) Menu Widgets
    QCheckBox *fb_unity_chk, *fb_custom_chk;
    QCheckBox *ctrl_p_chk, *ctrl_pi_chk, *ctrl_pd_chk, *ctrl_pid_chk, *ctrl_none_chk;
    std::string active_ctrl_type = "None";
    QLineEdit *fb_kp_edit, *fb_ki_edit, *fb_kd_edit;
    QLabel *fb_kp_lbl, *fb_ki_lbl, *fb_kd_lbl;

    QLineEdit *num_h_edit, *den_h_edit, *kh_edit;
    QLabel* h_status_lbl;
    MathFormulaWidget* h_math_w;
    PoleZeroEditorCard *h_poles_card, *h_zeros_card;

    QLineEdit *num_g_edit, *den_g_edit, *kg_edit;
    MathFormulaWidget *g_math_w, *c_math_w;

    MathFormulaWidget *t_sym_math_w, *t_eval_math_w, *l_open_math_w;
    QLineEdit *num_t_sym_edit, *den_t_sym_edit, *num_t_eval_edit, *den_t_eval_edit;
    QLabel* cl_telemetry_lbl;

    // Page 2: Keep (🔒) vs. Change (🔄) Synthesizer Widgets
    std::map<std::string, QPushButton*> lock_btns;
    std::map<std::string, QLineEdit*> val_edits;
    std::map<std::string, QLabel*> solved_lbls;
    std::map<std::string, QLabel*> note_lbls;
    std::map<std::string, QPushButton*> calc_toggle_btns;
    std::map<std::string, QFrame*> calc_drawer_frames;
    std::map<std::string, MathFormulaWidget*> calc_drawer_maths;
    std::map<std::string, bool> calc_expanded;
    QCheckBox* show_all_calcs_chk;
    QLineEdit* max_k_edit;

    QFrame* verdict_banner;
    QLabel *verdict_title, *verdict_desc;
    QFrame* bottom_formula_box;
    MathFormulaWidget* formula_math_w;
    ConstraintMatrixAnalysis last_analysis;

    // Page 3: Root Locus Lead / Lag / PD / PI Compensator Synthesizer Widgets
    QComboBox *comp_type_combo = nullptr, *comp_method_combo = nullptr;
    QLineEdit *comp_sd_re_edit = nullptr, *comp_sd_im_edit = nullptr;
    QLineEdit *comp_param_edit = nullptr;
    QLabel *comp_param_lbl = nullptr, *comp_def_lbl = nullptr, *comp_verdict_lbl = nullptr;
    MathFormulaWidget *comp_gc_math_w = nullptr, *comp_steps_math_w = nullptr;
    RootLocusCompensatorResult last_comp_res;

    // Anchor: right below `RootLocusCompensatorResult last_comp_res;` (around line 1080)
    std::function<void()> onApplyIdentifiedPlant;
    QPushButton* tab_btn_id = nullptr;

    // Page 4: Experimental Step & Bode Plot Identification Widgets
    QLineEdit *id_r0_edit = nullptr, *id_yss_edit = nullptr, *id_ypeak_edit = nullptr, *id_tval_edit = nullptr;
    QComboBox *id_tmode_combo = nullptr;
    QLineEdit *id_a1_edit = nullptr, *id_a0_edit = nullptr;
    MathFormulaWidget *id_step_tf_math = nullptr, *id_step_plant_math = nullptr;
    QLabel *id_step_summary_lbl = nullptr;
    QPushButton *id_load_plant_btn = nullptr;
    double solved_id_k_over_tau_ = 6.0, solved_id_a1_over_tau_ = 2.0, solved_id_a0_over_tau_ = 0.4;
    bool solved_id_plant_ok_ = false;

    QLineEdit *id_gm_edit = nullptr, *id_pm_edit = nullptr, *id_wval_edit = nullptr, *id_knew_edit = nullptr;
    QComboBox *id_wmode_combo = nullptr, *id_type_combo = nullptr;
    QLineEdit *id_wlow_edit = nullptr, *id_dblow_edit = nullptr;
    MathFormulaWidget *id_bode_math = nullptr;
    QLabel *id_bode_summary_lbl = nullptr;

    bool updating = false;

    DesignParametersDialog(SharedSystemModel* m,
                           std::map<std::string, bool>* lk,
                           std::map<std::string, double>* in,
                           std::function<void(const ConstraintMatrixAnalysis&)> apply_cb,
                           std::function<void(double)> maxk_cb,
                           QWidget* parent = nullptr,
                           std::function<void(const RootLocusCompensatorResult&)> comp_cb = nullptr,
                           std::function<void()> restore_cb = nullptr,
                           std::function<void()> id_cb = nullptr)
        : QDialog(parent), model(m), lock_map(lk), input_map(in),
          onApplyDesign(std::move(apply_cb)), onMaxKChanged(std::move(maxk_cb)),
          onApplyCompensator(std::move(comp_cb)), onRestoreUncompensated(std::move(restore_cb)),
          onApplyIdentifiedPlant(std::move(id_cb))
    {
        setWindowTitle("Spec Synthesizer, Feedback H(s), Compensator & Plot Identifier");
        resize(1160, 790);
        setStyleSheet(QString("QDialog { background-color: %1; }").arg(Theme::BG_WINDOW));

        auto* main_l = new QVBoxLayout(this);
        main_l->setContentsMargins(14, 10, 14, 12);
        main_l->setSpacing(8);

        // Top Header Bar with 4-Page Switcher
        auto* hdr_card = makeCard();
        auto* hdr_v = new QVBoxLayout(hdr_card);
        hdr_v->setContentsMargins(12, 8, 12, 8);
        hdr_v->setSpacing(4);

        auto* hdr_top = new QHBoxLayout();
        auto* main_title = new QLabel("Parameter Synthesizer, Compensator & Plot Identifier");
        main_title->setStyleSheet(QString("color: %1; font-size: 15px; font-weight: bold; border:none;").arg(Theme::TEXT_PRIMARY));

        tab_btn_fb    = new QPushButton("1. 🔁 Feedback H(s) & T(s)");
        tab_btn_synth = new QPushButton("2. 🎛 Keep (🔒) vs. Change (🔄)");
        tab_btn_comp  = new QPushButton("3. 📐 Lead / Lag Compensator");
        tab_btn_id    = new QPushButton("4. 📈 Identify from Plot");
        for (auto* b : {tab_btn_fb, tab_btn_synth, tab_btn_comp, tab_btn_id}) b->setCursor(Qt::PointingHandCursor);

        hdr_top->addWidget(main_title);
        hdr_top->addStretch();
        hdr_top->addWidget(tab_btn_fb);
        hdr_top->addWidget(tab_btn_synth);
        hdr_top->addWidget(tab_btn_comp);
        hdr_top->addWidget(tab_btn_id);
        hdr_v->addLayout(hdr_top);

        top_subtitle_lbl = new QLabel();
        top_subtitle_lbl->setStyleSheet(QString("color: %1; font-size: 11px; border:none;").arg(Theme::ACCENT_ZERO));
        hdr_v->addWidget(top_subtitle_lbl);
        main_l->addWidget(hdr_card);

        sub_stack = new QStackedWidget(this);
        sub_stack->addWidget(buildFeedbackAndTransferFunctionPage()); // Page 0
        sub_stack->addWidget(buildKeepChangeSynthesizerPage());       // Page 1
        sub_stack->addWidget(buildCompensatorDesignPage());           // Page 2
        sub_stack->addWidget(buildPlotIdentificationPage());          // Page 3
        main_l->addWidget(sub_stack, 1);

        connect(tab_btn_fb,    &QPushButton::clicked, this, [this]() { switchSubPage(0); });
        connect(tab_btn_synth, &QPushButton::clicked, this, [this]() { switchSubPage(1); });
        connect(tab_btn_comp,  &QPushButton::clicked, this, [this]() { switchSubPage(2); });
        connect(tab_btn_id,    &QPushButton::clicked, this, [this]() { switchSubPage(3); });

        switchSubPage(2);
        refreshFeedbackPage();
        refreshEvaluation();
        refreshCompensatorEvaluation();
        refreshPlotIdentification();
    }

    void switchSubPage(int idx) {
        sub_stack->setCurrentIndex(idx);
        QString active_ss = "QPushButton { background-color: #2563eb; color: #ffffff; border: 1px solid #38bdf8; border-radius: 5px; padding: 5px 11px; font-weight: bold; font-size: 11px; }";
        QString idle_ss   = QString("QPushButton { background-color: %1; color: %2; border: 1px solid %3; border-radius: 5px; padding: 5px 11px; font-weight: bold; font-size: 11px; }")
                            .arg(Theme::BG_INPUT, Theme::TEXT_SECONDARY, Theme::BORDER_INPUT);
        tab_btn_fb->setStyleSheet(idx == 0 ? active_ss : idle_ss);
        tab_btn_synth->setStyleSheet(idx == 1 ? active_ss : idle_ss);
        tab_btn_comp->setStyleSheet(idx == 2 ? active_ss : idle_ss);
        if (tab_btn_id) tab_btn_id->setStyleSheet(idx == 3 ? active_ss : idle_ss);

        if (idx == 0) {
            top_subtitle_lbl->setText("Feedback H(s) & Closed-Loop T(s) Menu: Enter Num_H(s) & Den_H(s) just like G(s), check P / PI / PD / PID, and inspect the resulting symbolic & numerical T(s)!");
            refreshFeedbackPage();
        } else if (idx == 1) {
            top_subtitle_lbl->setText("Keep (🔒) vs. Change (🔄) Synthesizer: Lock fixed design specs, solve changed parameters, and click '▶ Show Calc' on any row to see how it is calculated.");
            refreshEvaluation();
        } else if (idx == 2) {
            top_subtitle_lbl->setText("Root Locus Compensator Designer: Synthesize Lead, PD, Lag, or PI pole-zero compensators for Test Point s_d and overlay the compensated Root Locus against the dashed Ghost uncompensated locus!");
            refreshCompensatorEvaluation();
        } else {
            top_subtitle_lbl->setText("Experimental Plot Identifier: Read values off a printed Step Response or Open-Loop Bode plot to solve %OS, Tr, Tp, Ts, e_ss, K-shift stability, and unknown plant parameters (K, τ)!");
            refreshPlotIdentification();
        }
    }

    QWidget* buildPlotIdentificationPage() {
        auto* page = new QWidget();
        auto* split = new QSplitter(Qt::Horizontal, page);
        auto* root_l = new QHBoxLayout(page);
        root_l->setContentsMargins(0, 0, 0, 0);
        root_l->addWidget(split);

        // LEFT CARD: Experimental Step-Response System Identification (Q1b–g)
        auto* step_card = makeCard();
        auto* sl = new QVBoxLayout(step_card);
        sl->setContentsMargins(12, 10, 12, 10);
        sl->setSpacing(6);

        auto* s_hdr = new QLabel("1. Experimental Step-Response ID   c(t) ➔ Specs, T(s) & Plant (K, τ)");
        s_hdr->setWordWrap(true);
        s_hdr->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 12px; border:none;").arg(Theme::ACCENT_PID));
        sl->addWidget(s_hdr);

        auto* sg = new QGridLayout();
        sg->setHorizontalSpacing(8);
        sg->setVerticalSpacing(5);
        auto mkLbl = [](const QString& t) {
            auto* l = new QLabel(t);
            l->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border:none;").arg(Theme::TEXT_SECONDARY));
            return l;
        };

        id_r0_edit    = makeDarkEntry("1.0", 65);
        id_yss_edit   = makeDarkEntry("0.9375", 65);
        id_ypeak_edit = makeDarkEntry("1.18", 65);
        id_tmode_combo = new QComboBox();
        id_tmode_combo->addItems({"Peak Time Tp (s):", "Settling Time Ts (s):"});
        id_tmode_combo->setStyleSheet(QString("background-color: %1; color: %2; padding: 2px 4px; font-weight: bold; font-size: 10px;")
                                      .arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY));
        id_tval_edit  = makeDarkEntry("1.352", 65);

        sg->addWidget(mkLbl("Step Magnitude R₀:"), 0, 0); sg->addWidget(id_r0_edit,    0, 1);
        sg->addWidget(mkLbl("Steady-State y_ss:"), 0, 2); sg->addWidget(id_yss_edit,   0, 3);
        sg->addWidget(mkLbl("First Peak y_peak:"), 1, 0); sg->addWidget(id_ypeak_edit, 1, 1);
        sg->addWidget(id_tmode_combo,              1, 2); sg->addWidget(id_tval_edit,  1, 3);
        sl->addLayout(sg);

        auto* pm_hdr = new QLabel("Unity-Feedback Plant Matcher:   G(s) = K / (τ·s² + a₁·s + a₀)");
        pm_hdr->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border:none;").arg(Theme::ACCENT_ZERO));
        sl->addWidget(pm_hdr);

        auto* pg = new QHBoxLayout();
        id_a1_edit = makeDarkEntry("1.0", 60);
        id_a0_edit = makeDarkEntry("0.2", 60);
        pg->addWidget(mkLbl("Known a₁ (coeff of s):"));
        pg->addWidget(id_a1_edit);
        pg->addSpacing(8);
        pg->addWidget(mkLbl("Known a₀ (const term):"));
        pg->addWidget(id_a0_edit);
        pg->addStretch();
        sl->addLayout(pg);

        id_step_tf_math    = new MathFormulaWidget("", QColor(Theme::ACCENT_ZERO), QColor(Theme::BG_INPUT), 10);
        id_step_plant_math = new MathFormulaWidget("", QColor(Theme::ACCENT_PID),  QColor(Theme::BG_INPUT), 10);
        sl->addWidget(id_step_tf_math);
        sl->addWidget(id_step_plant_math);

        id_step_summary_lbl = new QLabel();
        id_step_summary_lbl->setWordWrap(true);
        id_step_summary_lbl->setStyleSheet(QString("background-color: %1; color: %2; font-family: Monospace; font-size: 10px; font-weight: bold; padding: 8px; border-radius: 5px; border: 1px solid %3;")
                                           .arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY, Theme::BORDER_INPUT));
        sl->addWidget(id_step_summary_lbl);

        id_load_plant_btn = makeActionBtn("✔ Load Identified G(s) into Suite (Unity FB, Kp=1) ➔", "#0b0e14", Theme::ACCENT_PID);
        sl->addWidget(id_load_plant_btn);
        sl->addStretch(1);

        // RIGHT CARD: Experimental Open-Loop Bode Plot Analyzer (Q5a–d)
        auto* bode_card = makeCard();
        auto* bl = new QVBoxLayout(bode_card);
        bl->setContentsMargins(12, 10, 12, 10);
        bl->setSpacing(6);

        auto* b_hdr = new QLabel("2. Experimental Open-Loop Bode Analyzer   L(jω) ➔ Stability @ K, Ts & e_ss");
        b_hdr->setWordWrap(true);
        b_hdr->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 12px; border:none;").arg(Theme::ACCENT_LOCUS));
        bl->addWidget(b_hdr);

        auto* bg = new QGridLayout();
        bg->setHorizontalSpacing(8);
        bg->setVerticalSpacing(5);

        id_gm_edit   = makeDarkEntry("13.0", 60);
        id_pm_edit   = makeDarkEntry("37.0", 60);
        id_wmode_combo = new QComboBox();
        id_wmode_combo->addItems({"ω_gc (0 dB OL):", "ω_BW (-3 dB CL):", "ω (-7 dB OL Est):"});
        id_wmode_combo->setStyleSheet(QString("background-color: %1; color: %2; padding: 2px 4px; font-weight: bold; font-size: 10px;")
                                      .arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY));
        id_wval_edit = makeDarkEntry("2.6", 60);
        id_knew_edit = makeDarkEntry("5.0", 60);

        id_type_combo = new QComboBox();
        id_type_combo->addItems({"Type 0 (0 dB/dec)", "Type 1 (-20 dB/dec)", "Type 2 (-40 dB/dec)"});
        id_type_combo->setStyleSheet(QString("background-color: %1; color: %2; padding: 2px 4px; font-weight: bold; font-size: 10px;")
                                     .arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY));
        id_wlow_edit  = makeDarkEntry("0.01", 60);
        id_dblow_edit = makeDarkEntry("36.0", 60);

        bg->addWidget(mkLbl("GM @ K=1 (dB):"),   0, 0); bg->addWidget(id_gm_edit,     0, 1);
        bg->addWidget(mkLbl("PM φ_M @ K=1 (°):"),0, 2); bg->addWidget(id_pm_edit,     0, 3);
        bg->addWidget(id_wmode_combo,            1, 0); bg->addWidget(id_wval_edit,   1, 1);
        bg->addWidget(mkLbl("Test Gain K_new:"), 1, 2); bg->addWidget(id_knew_edit,   1, 3);
        bg->addWidget(mkLbl("Low-ω Slope/Type:"),2, 0); bg->addWidget(id_type_combo,  2, 1);
        bg->addWidget(mkLbl("Low ω (rad/s):"),   2, 2); bg->addWidget(id_wlow_edit,   2, 3);
        bg->addWidget(mkLbl("Mag @ Low ω (dB):"),3, 0); bg->addWidget(id_dblow_edit,  3, 1);
        bl->addLayout(bg);

        id_bode_math = new MathFormulaWidget("", QColor(Theme::ACCENT_LOCUS), QColor(Theme::BG_INPUT), 10);
        bl->addWidget(id_bode_math);

        id_bode_summary_lbl = new QLabel();
        id_bode_summary_lbl->setWordWrap(true);
        id_bode_summary_lbl->setStyleSheet(QString("background-color: %1; color: %2; font-family: Monospace; font-size: 10px; font-weight: bold; padding: 8px; border-radius: 5px; border: 1px solid %3;")
                                           .arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY, Theme::BORDER_INPUT));
        bl->addWidget(id_bode_summary_lbl);
        bl->addStretch(1);

        split->addWidget(step_card);
        split->addWidget(bode_card);
        split->setStretchFactor(0, 1);
        split->setStretchFactor(1, 1);

        for (auto* ed : {id_r0_edit, id_yss_edit, id_ypeak_edit, id_tval_edit, id_a1_edit, id_a0_edit,
                         id_gm_edit, id_pm_edit, id_wval_edit, id_knew_edit, id_wlow_edit, id_dblow_edit}) {
            connect(ed, &QLineEdit::textChanged, this, [this]() { refreshPlotIdentification(); });
        }
        for (auto* cb : {id_tmode_combo, id_wmode_combo, id_type_combo}) {
            connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { refreshPlotIdentification(); });
        }
        connect(id_load_plant_btn, &QPushButton::clicked, this, [this]() {
            if (!solved_id_plant_ok_) return;
            Poly den_monic = {Complex(1.0, 0.0), Complex(solved_id_a1_over_tau_, 0.0), Complex(solved_id_a0_over_tau_, 0.0)};
            model->zeros.clear();
            model->poles = solvePolynomialRoots(den_monic);
            model->plant_gain = solved_id_k_over_tau_;
            model->unity_feedback_s = true;
            model->comp_enabled_s = false;
            model->pid_enabled = true;
            model->kp = 1.0; model->ki = 0.0; model->kd = 0.0;
            refreshFeedbackPage();
            refreshEvaluation();
            refreshCompensatorEvaluation();
            if (onApplyIdentifiedPlant) onApplyIdentifiedPlant();
            model->notify("plot_id");
        });

        return page;
    }

    void refreshPlotIdentification() {
        if (!id_r0_edit) return;

        // 1. Step-Response Identification
        double r0    = parseNumericInput(id_r0_edit->text().toStdString(), 1.0);
        double yss   = parseNumericInput(id_yss_edit->text().toStdString(), 0.9375);
        double ypk   = parseNumericInput(id_ypeak_edit->text().toStdString(), 1.18);
        double tval  = parseNumericInput(id_tval_edit->text().toStdString(), 1.352);
        double a1    = parseNumericInput(id_a1_edit->text().toStdString(), 1.0);
        double a0    = parseNumericInput(id_a0_edit->text().toStdString(), 0.2);
        bool use_tp  = (id_tmode_combo->currentIndex() == 0);

        solved_id_plant_ok_ = false;
        if (std::abs(r0) < 1e-9 || yss <= 1e-9 || tval <= 1e-6) {
            id_step_summary_lbl->setText("Enter positive R₀, y_ss, and timing (Tp or Ts).");
            id_load_plant_btn->setEnabled(false);
        } else {
            double sse = r0 - yss;
            double os_pct = std::max(0.0, ((ypk - yss) / yss) * 100.0);
            double zeta = (os_pct > 0.0) ? niseZetaFromOs(os_pct) : 1.0;
            double wn = 0.0;
            if (use_tp && zeta < 1.0 - 1e-6) {
                wn = PI / (tval * std::sqrt(std::max(1e-12, 1.0 - zeta * zeta)));
            } else {
                wn = 4.0 / (std::max(zeta, 1e-6) * tval);
            }
            double wd = (zeta < 1.0) ? (wn * std::sqrt(std::max(0.0, 1.0 - zeta * zeta))) : 0.0;
            double sig = zeta * wn;
            double ts_est = (sig > 1e-9) ? (4.0 / sig) : std::numeric_limits<double>::infinity();
            double tp_est = (wd > 1e-9) ? (PI / wd) : std::numeric_limits<double>::infinity();
            double tr_est = niseTrFromZetaWn(std::clamp(zeta, 0.0, 1.2), wn);
            double k_dc   = yss / r0;

            id_step_tf_math->setLatex(QString::fromStdString(
                "T(s) = \\frac{" + PRECISION.fmt(k_dc * wn * wn) + "}{s^2 + " +
                PRECISION.fmt(2.0 * sig) + "s + " + PRECISION.fmt(wn * wn) + "}"));

            QString plant_lines;
            if (a1 > 1e-9 && sig > 1e-9) {
                double tau_damp = a1 / (2.0 * sig);
                double k_from_wn = tau_damp * wn * wn - a0;
                bool has_dc_k = (std::abs(a0) > 1e-9 && std::abs(r0 - yss) > 1e-7 && (yss / (r0 - yss)) > 0.0);
                double k_final = has_dc_k ? (a0 * yss / (r0 - yss)) : k_from_wn;
                double tau_freq = (a0 + k_final) / std::max(wn * wn, 1e-9);

                if (tau_damp > 1e-7 && k_final > 0.0) {
                    solved_id_plant_ok_ = true;
                    solved_id_k_over_tau_  = k_final / tau_damp;
                    solved_id_a1_over_tau_ = a1 / tau_damp;
                    solved_id_a0_over_tau_ = a0 / tau_damp;

                    id_step_plant_math->setLatex(QString::fromStdString(
                        "K = " + PRECISION.fmt(k_final) + ", \\quad \\tau = \\frac{a_1}{2\\zeta\\omega_n} = " +
                        PRECISION.fmt(tau_damp) + " \\;\\Rightarrow\\; G(s) = \\frac{" + PRECISION.fmt(k_final) + "}{" +
                        PRECISION.fmt(tau_damp) + "s^2 + " + PRECISION.fmt(a1) + "s + " + PRECISION.fmt(a0) + "}"));

                    plant_lines = QString("\n• Solved Plant (K, τ) : K = %1   |   τ = %2  (ωn² cross-check τ = %3)")
                        .arg(QString::fromStdString(PRECISION.fmt(k_final)))
                        .arg(QString::fromStdString(PRECISION.fmt(tau_damp)))
                        .arg(QString::fromStdString(PRECISION.fmt(tau_freq)));
                }
            }
            if (!solved_id_plant_ok_) {
                // Fallback: load closed-loop T(s) equivalent open-loop Type-1 if a0=0 and y_ss=R0
                id_step_plant_math->setLatex("\\text{Check } a_1 > 0 \\text{ and } R_0 > y_{\\mathrm{ss}} \\text{ (if } a_0 > 0\\text{) to match } (K, \\tau)");
            }
            id_load_plant_btn->setEnabled(solved_id_plant_ok_);

            id_step_summary_lbl->setText(QString(
                "• Overshoot & Error   : %OS = %1%   |   S.S.E. (R₀ − y_ss) = %2\n"
                "• 2nd-Order Poles     : ζ = %3   |   ωn = %4 rad/s   (σd = %5, ωd = %6)\n"
                "• Timing Estimates    : Tr (10–90%) ≈ %7 s   |   Tp ≈ %8 s   |   Ts (±2%) ≈ %9 s%10")
                .arg(QString::fromStdString(PRECISION.fmt(os_pct)))
                .arg(QString::fromStdString(PRECISION.fmt(sse)))
                .arg(QString::fromStdString(PRECISION.fmt(zeta)))
                .arg(QString::fromStdString(PRECISION.fmt(wn)))
                .arg(QString::fromStdString(PRECISION.fmt(sig)))
                .arg(QString::fromStdString(PRECISION.fmt(wd)))
                .arg(QString::fromStdString(PRECISION.fmt(tr_est)))
                .arg(QString::fromStdString(PRECISION.fmt(tp_est)))
                .arg(QString::fromStdString(PRECISION.fmt(ts_est)))
                .arg(plant_lines));
        }

        // 2. Open-Loop Bode Plot Analyzer (Q5a–d)
        double gm_db  = parseNumericInput(id_gm_edit->text().toStdString(), 13.0);
        double pm_deg = parseNumericInput(id_pm_edit->text().toStdString(), 37.0);
        double w_val  = std::max(1e-6, parseNumericInput(id_wval_edit->text().toStdString(), 2.6));
        double k_new  = std::max(1e-6, parseNumericInput(id_knew_edit->text().toStdString(), 5.0));
        int sys_type  = id_type_combo->currentIndex();
        double w_low  = std::max(1e-6, parseNumericInput(id_wlow_edit->text().toStdString(), 0.01));
        double db_low = parseNumericInput(id_dblow_edit->text().toStdString(), 36.0);

        double dk_db  = 20.0 * std::log10(k_new);
        double gm_new = gm_db - dk_db;
        double k_crit = std::pow(10.0, gm_db / 20.0);
        QString stab_verdict = (gm_new > 0.05) ? "STABLE" : ((gm_new < -0.05) ? "UNSTABLE" : "MARGINALLY STABLE");

        double z_bode = niseZetaFromPm(std::clamp(pm_deg, 0.1, 89.9));
        double os_bode = niseOsFromZeta(z_bode);
        bool is_wgc = (id_wmode_combo->currentIndex() == 0);
        double wn_bode = is_wgc ? niseWnFromWgcZeta(w_val, z_bode) : niseWnFromBwZeta(w_val, z_bode);
        double ts_bode = is_wgc ? niseTsFromWgcZeta(w_val, z_bode) : niseTsFromBwZeta(w_val, z_bode);
        double tp_bode = is_wgc ? niseTpFromWgcZeta(w_val, z_bode) : niseTpFromBwZeta(w_val, z_bode);

        double mag_low = std::pow(10.0, db_low / 20.0);
        QString err_line;
        if (sys_type == 0) {
            double kp_s = mag_low;
            double ess_step = 1.0 / (1.0 + kp_s);
            err_line = QString("• Type 0 Static Error : Kp = 10^(%1/20) = %2  ➔  Unit-Step e_ss = 1/(1+Kp) = %3")
                .arg(QString::fromStdString(PRECISION.fmt(db_low)))
                .arg(QString::fromStdString(PRECISION.fmt(kp_s)))
                .arg(QString::fromStdString(PRECISION.fmt(ess_step)));
        } else if (sys_type == 1) {
            double kv_s = w_low * mag_low;
            err_line = QString("• Type 1 Static Error : Kv ≈ ω·10^(dB/20) = %1  ➔  Step e_ss = 0  |  Ramp e_ss = %2")
                .arg(QString::fromStdString(PRECISION.fmt(kv_s)))
                .arg(QString::fromStdString(PRECISION.fmt(1.0 / std::max(kv_s, 1e-12))));
        } else {
            double ka_s = w_low * w_low * mag_low;
            err_line = QString("• Type 2 Static Error : Ka ≈ ω²·10^(dB/20) = %1  ➔  Step/Ramp e_ss = 0  |  Parabola e_ss = %2")
                .arg(QString::fromStdString(PRECISION.fmt(ka_s)))
                .arg(QString::fromStdString(PRECISION.fmt(1.0 / std::max(ka_s, 1e-12))));
        }

        id_bode_math->setLatex(QString::fromStdString(
            "\\Delta K = 20\\log_{10}(" + PRECISION.fmt(k_new) + ") = " + PRECISION.fmt(dk_db, true) +
            "\\;\\mathrm{dB} \\;\\Rightarrow\\; \\mathrm{GM}_{\\mathrm{new}} = " + PRECISION.fmt(gm_db) +
            " - (" + PRECISION.fmt(dk_db) + ") = " + PRECISION.fmt(gm_new, true) +
            "\\;\\mathrm{dB} \\quad (K_{\\max} = " + PRECISION.fmt(k_crit) + ")"));

        id_bode_summary_lbl->setText(QString(
            "• Stability @ K = %1  : %2  (20·log10(%1) = %3 dB %4 GM = %5 dB; K_crit = %6)\n"
            "• Damping from φ_M    : ζ ≈ %7   |   %OS ≈ %8%   |   ωn ≈ %9 rad/s\n"
            "• Step Timing (K=1)   : Ts (±2%) ≈ %10 s   |   Tp ≈ %11 s\n%12")
            .arg(QString::fromStdString(PRECISION.fmt(k_new)))
            .arg(stab_verdict)
            .arg(QString::fromStdString(PRECISION.fmt(dk_db, true)))
            .arg(gm_new < 0.0 ? "exceeds" : "is within")
            .arg(QString::fromStdString(PRECISION.fmt(gm_db)))
            .arg(QString::fromStdString(PRECISION.fmt(k_crit)))
            .arg(QString::fromStdString(PRECISION.fmt(z_bode)))
            .arg(QString::fromStdString(PRECISION.fmt(os_bode)))
            .arg(QString::fromStdString(PRECISION.fmt(wn_bode)))
            .arg(QString::fromStdString(PRECISION.fmt(ts_bode)))
            .arg(QString::fromStdString(PRECISION.fmt(tp_bode)))
            .arg(err_line));
    }
private:
    QPushButton* comp_apply_btn = nullptr;

    QWidget* buildCompensatorDesignPage() {
        auto* page = new QWidget();
        auto* vl = new QVBoxLayout(page);
        vl->setContentsMargins(0, 0, 0, 0);
        vl->setSpacing(8);

        // 1. Top Controls Card
        auto* ctrl_card = makeCard();
        auto* cl = new QVBoxLayout(ctrl_card);
        cl->setContentsMargins(12, 8, 12, 8);
        cl->setSpacing(6);

        auto* row1 = new QHBoxLayout();
        auto* t_lbl = new QLabel("Compensator Type:");
        t_lbl->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border:none;").arg(Theme::ACCENT_ZERO));
        comp_type_combo = new QComboBox();
        comp_type_combo->addItems({
            "Lead Compensator   Gc(s) = Kc (s + zc) / (s + pc)   [Single Stage, Δθ > 0°]",
            "2-Stage Double Lead   Gc(s) = Kc ((s + zc) / (s + pc))²   [Large Δθ > 65°]",
            "Ideal PD Compensator   Gc(s) = Kc (s + zc)   [Single Zero]",
            "Lag Compensator   Gc(s) = Kc (s + z_lag) / (s + p_lag)   [Boost Error Constant]",
            "Ideal PI Compensator   Gc(s) = Kc (s + zc) / s   [Pole at Origin s = 0]"
        });
        comp_type_combo->setStyleSheet(QString("background-color: %1; color: %2; padding: 4px 8px; font-weight: bold; font-size: 11px;")
                                       .arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY));

        auto* m_lbl = new QLabel("Placement Method:");
        m_lbl->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border:none;").arg(Theme::ACCENT_PID));
        comp_method_combo = new QComboBox();
        comp_method_combo->addItems({
            "Angle Bisector Method (Min Kc / Max α)",
            "Cancel Slowest Real Plant Pole (zc = -p_plant)",
            "User-Specified Zero Location zc (s = -zc)"
        });
        comp_method_combo->setStyleSheet(QString("background-color: %1; color: %2; padding: 4px 8px; font-weight: bold; font-size: 11px;")
                                         .arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY));

        row1->addWidget(t_lbl);
        row1->addWidget(comp_type_combo, 1);
        row1->addSpacing(12);
        row1->addWidget(m_lbl);
        row1->addWidget(comp_method_combo, 1);
        cl->addLayout(row1);

        auto* row2 = new QHBoxLayout();
        auto* sd_lbl = new QLabel("Target Closed-Loop Pole  s_d = σ ± jωd :");
        sd_lbl->setStyleSheet("color: #facc15; font-weight: bold; font-size: 11px; border:none;");
        auto* re_l = new QLabel("Real (σ):");
        re_l->setStyleSheet("color: #94a3b8; font-size: 11px; font-weight: bold; border:none;");
        comp_sd_re_edit = makeDarkEntry(QString::number(model->test_point.real(), 'g', 6), 75);
        auto* im_l = new QLabel("Imag (jωd):");
        im_l->setStyleSheet("color: #94a3b8; font-size: 11px; font-weight: bold; border:none;");
        comp_sd_im_edit = makeDarkEntry(QString::number(std::abs(model->test_point.imag()) > 1e-4 ? std::abs(model->test_point.imag()) : 2.0, 'g', 6), 75);

        auto* pull_tp_btn = makeActionBtn("📍 Pull Current Test Point s", Theme::TEXT_PRIMARY, Theme::BG_INPUT);
        auto* pull_spec_btn = makeActionBtn("🎯 Pull from Locked (ζ, ωn)", Theme::ACCENT_ZERO, Theme::BG_INPUT);

        comp_param_lbl = new QLabel("Custom Zero zc (s = -zc):");
        comp_param_lbl->setStyleSheet("color: #38bdf8; font-size: 11px; font-weight: bold; border:none;");
        comp_param_edit = makeDarkEntry("2.0", 65);

        row2->addWidget(sd_lbl);
        row2->addWidget(re_l);
        row2->addWidget(comp_sd_re_edit);
        row2->addWidget(im_l);
        row2->addWidget(comp_sd_im_edit);
        row2->addWidget(pull_tp_btn);
        row2->addWidget(pull_spec_btn);
        row2->addStretch();
        row2->addWidget(comp_param_lbl);
        row2->addWidget(comp_param_edit);
        cl->addLayout(row2);

        comp_def_lbl = new QLabel();
        comp_def_lbl->setStyleSheet("color: #fde68a; font-family: Monospace; font-size: 11px; font-weight: bold; border:none;");
        cl->addWidget(comp_def_lbl);
        vl->addWidget(ctrl_card);

        // 2. Synthesized Gc(s) & Step-by-Step Trigonometric Derivation Card (Compact Vertical Packing!)
        auto* math_card = makeCard();
        math_card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
        auto* ml = new QVBoxLayout(math_card);
        ml->setContentsMargins(12, 10, 12, 10);
        ml->setSpacing(6);

        auto* gc_hdr = new QLabel("1. SYNTHESIZED COMPENSATOR TRANSFER FUNCTION  Gc(s)  &  REQUIRED LOOP GAIN  Kc");
        gc_hdr->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border:none;").arg(Theme::ACCENT_PID));
        comp_gc_math_w = new MathFormulaWidget("", QColor(Theme::TEXT_PRIMARY), QColor(Theme::BG_INPUT), 12);

        auto* st_hdr = new QLabel("2. STEP-BY-STEP GEOMETRIC & TRIGONOMETRIC SYNTHESIS AT  s_d");
        st_hdr->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border:none;").arg(Theme::ACCENT_ZERO));
        comp_steps_math_w = new MathFormulaWidget("", QColor(Theme::ACCENT_ZERO), QColor(Theme::BG_INPUT), 11);

        comp_verdict_lbl = new QLabel();
        comp_verdict_lbl->setWordWrap(true);
        comp_verdict_lbl->setStyleSheet("color: #a7f3d0; font-family: Monospace; font-size: 11px; font-weight: bold; border:none;");

        ml->addWidget(gc_hdr);
        ml->addWidget(comp_gc_math_w);
        ml->addSpacing(6);
        ml->addWidget(st_hdr);
        ml->addWidget(comp_steps_math_w);
        ml->addSpacing(6);
        ml->addWidget(comp_verdict_lbl);
        vl->addWidget(math_card);
        vl->addStretch(1); // Pushes all spare dialog height below math_card so formulas stay tightly grouped!

        // 3. Bottom Action Bar: Apply with Ghost RL Overlay or Restore Uncompensated Plant
        auto* act_card = makeCard();
        auto* al = new QHBoxLayout(act_card);
        al->setContentsMargins(12, 8, 12, 8);

        auto* ghost_info = new QLabel("👻 Applying snapshots the uncompensated plant as a dashed Ghost Root Locus so you can compare both curves side-by-side.");
        ghost_info->setStyleSheet("color: #94a3b8; font-size: 11px; border:none;");

        auto* restore_btn = makeActionBtn("↺ Restore Uncompensated Plant", "#f87171", Theme::BG_INPUT);
        comp_apply_btn = makeActionBtn("✔ Apply Compensator & Pin Ghost RL ➔", "#0b0e14", Theme::ACCENT_PID);

        al->addWidget(ghost_info, 1);
        al->addWidget(restore_btn);
        al->addSpacing(8);
        al->addWidget(comp_apply_btn);
        vl->addWidget(act_card);

        // Connections
        connect(comp_type_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
            if (idx == 0 || idx == 1) { // Single Lead or 2-Stage Double Lead
                comp_method_combo->setEnabled(idx == 0); // 2-Stage uses optimal Angle Bisector per stage
                int m_idx = (idx == 0) ? comp_method_combo->currentIndex() : 0;
                comp_param_lbl->setText("Custom Zero zc (s = -zc):");
                comp_param_lbl->setVisible(idx == 0 && m_idx == 2);
                comp_param_edit->setVisible(idx == 0 && m_idx == 2);
            } else if (idx == 2) { // Ideal PD
                comp_method_combo->setEnabled(false);
                comp_param_lbl->setVisible(false);
                comp_param_edit->setVisible(false);
            } else if (idx == 3) { // Lag
                comp_method_combo->setEnabled(false);
                comp_param_lbl->setText("Error Boost Ratio β = z_lag/p_lag (>1):");
                comp_param_edit->setText("5.0");
                comp_param_lbl->setVisible(true);
                comp_param_edit->setVisible(true);
            } else { // Ideal PI
                comp_method_combo->setEnabled(false);
                comp_param_lbl->setText("PI Zero Location zc (s = -zc):");
                comp_param_edit->setText("0.2");
                comp_param_lbl->setVisible(true);
                comp_param_edit->setVisible(true);
            }
            refreshCompensatorEvaluation();
        });

        connect(comp_method_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int m_idx) {
            bool show_p = (comp_type_combo->currentIndex() == 0 && m_idx == 2);
            comp_param_lbl->setVisible(show_p);
            comp_param_edit->setVisible(show_p);
            refreshCompensatorEvaluation();
        });

        for (auto* ed : {comp_sd_re_edit, comp_sd_im_edit, comp_param_edit}) {
            connect(ed, &QLineEdit::textEdited, this, [this]() { refreshCompensatorEvaluation(); });
        }

        connect(pull_tp_btn, &QPushButton::clicked, this, [this]() {
            comp_sd_re_edit->setText(QString::number(model->test_point.real(), 'g', 6));
            comp_sd_im_edit->setText(QString::number(std::abs(model->test_point.imag()), 'g', 6));
            refreshCompensatorEvaluation();
        });

        connect(pull_spec_btn, &QPushButton::clicked, this, [this]() {
            refreshEvaluation();
            double sig = last_analysis.solved["sigma_d"];
            double wd  = last_analysis.solved["omega_d"];
            comp_sd_re_edit->setText(QString::number(-std::abs(sig), 'g', 6));
            comp_sd_im_edit->setText(QString::number(std::abs(wd), 'g', 6));
            refreshCompensatorEvaluation();
        });

        connect(comp_apply_btn, &QPushButton::clicked, this, [this]() {
            refreshCompensatorEvaluation();
            if (last_comp_res.valid && onApplyCompensator) {
                onApplyCompensator(last_comp_res);
            }
        });

        connect(restore_btn, &QPushButton::clicked, this, [this]() {
            if (onRestoreUncompensated) onRestoreUncompensated();
            refreshCompensatorEvaluation();
        });

        comp_param_lbl->setVisible(false);
        comp_param_edit->setVisible(false);
        return page;
    }

    void refreshCompensatorEvaluation() {
        if (!comp_sd_re_edit) return;
        double sig = parseNumericInput(comp_sd_re_edit->text().toStdString(), -2.0);
        double wd  = std::abs(parseNumericInput(comp_sd_im_edit->text().toStdString(), 2.0));
        Complex sd(sig, wd);

        auto loop_poles = model->uncompensatedLoopPolesS();
        auto loop_zeros = model->uncompensatedLoopZerosS();
        double loop_gain = model->uncompensatedLoopGainS();
        auto ev = evaluateTransferFunction(loop_poles, loop_zeros, sd, loop_gain);
        double def_deg = computeAngleDeficiency(ev.angle_deg); // signed in [-180, 180]

        comp_def_lbl->setText(QString(
            "Uncompensated Evaluation @ s_d = %1 + j%2 :   ∠G(s_d)H(s_d) = %3°   •   |G(s_d)H(s_d)| = %4   •   Angle Deficiency Δθ = %5°")
            .arg(QString::fromStdString(PRECISION.fmt(sig)))
            .arg(QString::fromStdString(PRECISION.fmt(wd)))
            .arg(QString::fromStdString(PRECISION.fmt(ev.angle_deg)))
            .arg(QString::fromStdString(PRECISION.fmt(ev.magnitude)))
            .arg(QString::fromStdString(PRECISION.fmt(def_deg, true))));

        RootLocusCompensatorResult res;
        res.s_target = sd;
        res.angle_def_deg = def_deg;
        res.valid = true;
        std::string err_reason;
        std::string warn_note;

        if (sig >= -1e-5) {
            res.valid = false;
            err_reason = "✖ Target pole s_d must lie strictly in the Left-Half Plane (Real σ < 0).";
        }

        int type_idx = comp_type_combo->currentIndex();
        int meth_idx = comp_method_combo->currentIndex();
        double param_v = std::max(1e-4, std::abs(parseNumericInput(comp_param_edit->text().toStdString(), 2.0)));

        double psi_rad = std::atan2(wd, sig); // in (0, pi) when wd > 0
        double psi_deg = psi_rad * 180.0 / PI;

        if (res.valid && (type_idx == 0 || type_idx == 1 || type_idx == 2)) {
            // Lead / 2-Stage Lead / Ideal PD all require positive phase lead (def_deg > 0) and wd > 0
            if (wd < 1e-4) {
                res.valid = false;
                err_reason = "✖ Lead / PD synthesis requires a complex target pole (Imag ω_d > 0).";
            } else if (def_deg <= 0.25) {
                res.valid = false;
                err_reason = (std::abs(def_deg) <= 0.25)
                    ? "ℹ Target s_d already lies on the uncompensated Root Locus (Δθ ≈ 0°) — pure gain K suffices!"
                    : "✖ Negative Angle Deficiency (Δθ = " + PRECISION.fmt(def_deg, true) +
                      "° < 0°): phase lag is required here, not phase lead.";
            }
        }

        if (res.valid) {
            if (type_idx == 0) {
                // 1-STAGE LEAD COMPENSATOR
                res.comp_type = "Lead";
                res.stages = 1;
                res.has_zero = true;
                res.has_pole = true;
                double phi_deg = def_deg;
                double phi_rad = phi_deg * PI / 180.0;

                if (phi_deg > 70.0 && phi_deg < psi_deg - 0.5) {
                    warn_note = "  [⚠ Δθ > 70° requires high pole ratio α; consider 2-Stage Double Lead]";
                }

                if (meth_idx == 0) {
                    res.method_name = "Angle Bisector Method";
                    if (phi_deg >= psi_deg - 0.5) {
                        res.valid = false;
                        err_reason = "✖ Infeasible for 1-Stage LHP Lead: Δθ = " + PRECISION.fmt(phi_deg) +
                                     "° ≥ ψ = " + PRECISION.fmt(psi_deg) +
                                     "° (any LHP zero/pole pair has max phase < ψ, else z_c is forced into the RHP!). "
                                     "Select '2-Stage Double Lead' above.";
                    } else {
                        double theta_p = 0.5 * (psi_rad - phi_rad);
                        double theta_z = 0.5 * (psi_rad + phi_rad);
                        res.z_c = -sig + wd / std::tan(theta_z);
                        res.p_c = -sig + wd / std::tan(theta_p);
                        res.steps_latex =
                            "\\phi_{\\mathrm{lead}} = \\Delta\\theta = " + PRECISION.fmt(phi_deg) + "^\\circ, \\quad "
                            "ψ = \\angle s_d = " + PRECISION.fmt(psi_deg) + "^\\circ ⟹ "
                            "\\theta_z = " + PRECISION.fmt(theta_z * 180.0 / PI) + "^\\circ, \\; "
                            "\\theta_p = " + PRECISION.fmt(theta_p * 180.0 / PI) + "^\\circ ⟹ "
                            "z_c = " + PRECISION.fmt(res.z_c) + ", \\; p_c = " + PRECISION.fmt(res.p_c);
                    }
                } else if (meth_idx == 1) {
                    res.method_name = "Pole-Cancellation Method";
                    double p_cancel = -1.0;
                    for (const auto& p : model->poles) {
                        if (std::abs(p.imag()) < 1e-5 && p.real() < -1e-4) {
                            if (p_cancel < 0.0 || std::abs(p.real()) < p_cancel) p_cancel = -p.real();
                        }
                    }
                    if (p_cancel < 0.0) {
                        res.valid = false;
                        err_reason = "✖ Pole-Cancellation unavailable: Plant G(s) has no negative real poles (excluding s = 0) to cancel.";
                    } else {
                        res.z_c = p_cancel;
                        double theta_z = std::atan2(wd, sig + res.z_c);
                        double theta_z_deg = theta_z * 180.0 / PI;
                        if (phi_deg >= theta_z_deg - 0.5) {
                            res.valid = false;
                            err_reason = "✖ Infeasible Pole-Cancellation: cancelling s = -" + PRECISION.fmt(res.z_c) +
                                         " only gives θ_z = " + PRECISION.fmt(theta_z_deg) +
                                         "°, which cannot supply Δθ = " + PRECISION.fmt(phi_deg) +
                                         "° with any finite LHP pole! Use Angle Bisector or 2-Stage Double Lead.";
                        } else {
                            double theta_p = theta_z - phi_rad;
                            res.p_c = -sig + wd / std::tan(theta_p);
                            res.steps_latex =
                                "z_c = p_{\\mathrm{plant}} = " + PRECISION.fmt(res.z_c) + " ⟹ "
                                "\\theta_z = " + PRECISION.fmt(theta_z_deg) + "^\\circ, \\quad "
                                "\\theta_p = \\theta_z - \\Delta\\theta = " + PRECISION.fmt(theta_p * 180.0 / PI) + "^\\circ ⟹ "
                                "p_c = -\\sigma_d + \\frac{\\omega_d}{\\tan\\theta_p} = " + PRECISION.fmt(res.p_c);
                        }
                    }
                } else {
                    res.method_name = "User-Specified Zero z_c";
                    res.z_c = param_v;
                    double theta_z = std::atan2(wd, sig + res.z_c);
                    double theta_z_deg = theta_z * 180.0 / PI;
                    if (phi_deg >= theta_z_deg - 0.5) {
                        res.valid = false;
                        err_reason = "✖ Infeasible User Zero z_c = " + PRECISION.fmt(res.z_c) +
                                     ": zero angle θ_z = " + PRECISION.fmt(theta_z_deg) +
                                     "° ≤ required Δθ = " + PRECISION.fmt(phi_deg) +
                                     "° (move zero closer to origin / decrease z_c so θ_z > Δθ).";
                    } else {
                        double theta_p = theta_z - phi_rad;
                        res.p_c = -sig + wd / std::tan(theta_p);
                        res.steps_latex =
                            "z_c = " + PRECISION.fmt(res.z_c) + " ⟹ "
                            "\\theta_z = " + PRECISION.fmt(theta_z_deg) + "^\\circ, \\quad "
                            "\\theta_p = \\theta_z - \\Delta\\theta = " + PRECISION.fmt(theta_p * 180.0 / PI) + "^\\circ ⟹ "
                            "p_c = " + PRECISION.fmt(res.p_c);
                    }
                }
            } else if (type_idx == 1) {
                // 2-STAGE CASCADED DOUBLE LEAD: Gc(s) = Kc * ((s + zc)/(s + pc))^2
                res.comp_type = "DoubleLead";
                res.stages = 2;
                res.method_name = "2-Stage Cascaded Angle Bisector";
                res.has_zero = true;
                res.has_pole = true;
                double half_phi_deg = 0.5 * def_deg;
                double half_phi_rad = half_phi_deg * PI / 180.0;

                if (half_phi_deg >= psi_deg - 0.5) {
                    res.valid = false;
                    err_reason = "✖ Infeasible even for 2-Stage Lead: Δθ/2 = " + PRECISION.fmt(half_phi_deg) +
                                 "° ≥ ψ = " + PRECISION.fmt(psi_deg) + "°.";
                } else {
                    double theta_p = 0.5 * (psi_rad - half_phi_rad);
                    double theta_z = 0.5 * (psi_rad + half_phi_rad);
                    res.z_c = -sig + wd / std::tan(theta_z);
                    res.p_c = -sig + wd / std::tan(theta_p);
                    res.steps_latex =
                        "\\phi_{\\mathrm{stage}} = \\frac{\\Delta\\theta}{2} = " + PRECISION.fmt(half_phi_deg) + "^\\circ, \\quad "
                        "ψ = " + PRECISION.fmt(psi_deg) + "^\\circ ⟹ "
                        "\\theta_z = " + PRECISION.fmt(theta_z * 180.0 / PI) + "^\\circ, \\; "
                        "\\theta_p = " + PRECISION.fmt(theta_p * 180.0 / PI) + "^\\circ ⟹ "
                        "z_c = " + PRECISION.fmt(res.z_c) + ", \\; p_c = " + PRECISION.fmt(res.p_c);
                }
            } else if (type_idx == 2) {
                // IDEAL PD COMPENSATOR: Gc(s) = Kc (s + zc)
                res.comp_type = "PD";
                res.stages = 1;
                res.method_name = "Exact Angle Deficiency Zero Placement";
                res.has_zero = true;
                res.has_pole = false;
                double phi_deg = def_deg;
                double phi_rad = phi_deg * PI / 180.0;
                if (phi_deg >= psi_deg - 0.2) {
                    res.valid = false;
                    err_reason = "✖ Infeasible for Minimum-Phase Ideal PD: Δθ = " + PRECISION.fmt(phi_deg) +
                                 "° ≥ ψ = " + PRECISION.fmt(psi_deg) +
                                 "° (a single LHP zero s = -z_c with z_c > 0 can contribute at most ψ = " +
                                 PRECISION.fmt(psi_deg) + "°!). Use 2-Stage Double Lead instead.";
                } else {
                    res.z_c = -sig + wd / std::tan(phi_rad);
                    res.p_c = 0.0;
                    res.steps_latex =
                        "\\theta_z = \\Delta\\theta = " + PRECISION.fmt(phi_deg) + "^\\circ ⟹ "
                        "z_c = -\\sigma_d + \\frac{\\omega_d}{\\tan(\\Delta\\theta)} = " + PRECISION.fmt(res.z_c);
                }
            } else if (type_idx == 3) {
                // LAG COMPENSATOR: Gc(s) = Kc (s + z_lag) / (s + p_lag)
                res.comp_type = "Lag";
                res.stages = 1;
                res.method_name = "Small-Angle Origin Placement (z_lag = |σ_d|/10)";
                res.has_zero = true;
                res.has_pole = true;
                double beta = std::max(1.05, param_v);
                res.z_c = std::max(0.02, std::abs(sig) * 0.10);
                res.p_c = res.z_c / beta;
                double lag_ang = (std::atan2(wd, sig + res.z_c) - std::atan2(wd, sig + res.p_c)) * 180.0 / PI;
                res.steps_latex =
                    "\\beta = \\frac{z_{\\mathrm{lag}}}{p_{\\mathrm{lag}}} = " + PRECISION.fmt(beta) + ", \\quad "
                    "z_{\\mathrm{lag}} = 0.1|\\sigma_d| = " + PRECISION.fmt(res.z_c) + " ⟹ "
                    "p_{\\mathrm{lag}} = \\frac{z_{\\mathrm{lag}}}{\\beta} = " + PRECISION.fmt(res.p_c) + " \\quad "
                    "(\\Delta\\theta_{\\mathrm{lag}} = " + PRECISION.fmt(lag_ang) + "^\\circ)";
            } else {
                // IDEAL PI COMPENSATOR: Gc(s) = Kc (s + zc) / s
                res.comp_type = "PI";
                res.stages = 1;
                res.method_name = "Integrator at s = 0 + Nearby Zero s = -z_c";
                res.has_zero = true;
                res.has_pole = true;
                res.z_c = std::max(0.01, param_v);
                res.p_c = 0.0;
                double pi_ang = (std::atan2(wd, sig + res.z_c) - std::atan2(wd, sig)) * 180.0 / PI;
                res.steps_latex =
                    "p_c = 0, \\quad z_c = " + PRECISION.fmt(res.z_c) + " \\quad "
                    "(\\Delta\\theta_{\\mathrm{PI}} = " + PRECISION.fmt(pi_ang) + "^\\circ \\; \\mathrm{at} \\; s_d)";
            }
        }

        if (!res.valid) {
            res.gc_latex = "\\mathrm{Infeasible\\; Minimum-Phase\\; LHP\\; Design\\; at}\\; s_d";
            res.steps_latex = "ψ = \\angle s_d = " + PRECISION.fmt(psi_deg) + "^\\circ, \\quad "
                              "\\Delta\\theta = " + PRECISION.fmt(def_deg, true) + "^\\circ";
            res.summary_text = err_reason;
            comp_gc_math_w->setLatex(QString::fromStdString(res.gc_latex));
            comp_steps_math_w->setLatex(QString::fromStdString(res.steps_latex));
            comp_verdict_lbl->setStyleSheet("color: #f87171; font-family: Monospace; font-size: 11px; font-weight: bold; border:none;");
            comp_verdict_lbl->setText(QString::fromStdString(res.summary_text));
            if (comp_apply_btn) comp_apply_btn->setEnabled(false);
            last_comp_res = res;
            return;
        }

        // Compute compensated magnitude & required loop gain Kc at s_d
        std::vector<Complex> comp_poles = loop_poles;
        std::vector<Complex> comp_zeros = loop_zeros;
        for (int s = 0; s < res.stages; ++s) {
            if (res.has_zero) comp_zeros.push_back(Complex(-res.z_c, 0.0));
            if (res.has_pole) comp_poles.push_back(Complex(-res.p_c, 0.0));
        }

        auto ev_comp = evaluateTransferFunction(comp_poles, comp_zeros, sd, loop_gain);
        res.k_c = std::isfinite(ev_comp.rl_gain_k) ? ev_comp.rl_gain_k : 1.0;

        if (res.comp_type == "PD") {
            res.gc_latex = "G_c(s) = K_c (s + " + PRECISION.fmt(res.z_c) + "), \\quad K_c = " + PRECISION.fmt(res.k_c);
        } else if (res.comp_type == "PI") {
            res.gc_latex = "G_c(s) = K_c \\frac{s + " + PRECISION.fmt(res.z_c) + "}{s}, \\quad K_c = " + PRECISION.fmt(res.k_c);
        } else if (res.comp_type == "DoubleLead") {
            res.gc_latex = "G_c(s) = K_c \\left(\\frac{s + " + PRECISION.fmt(res.z_c) + "}{s + " + PRECISION.fmt(res.p_c) + "}\\right)^2, \\quad K_c = " + PRECISION.fmt(res.k_c);
        } else {
            res.gc_latex = "G_c(s) = K_c \\frac{s + " + PRECISION.fmt(res.z_c) + "}{s + " + PRECISION.fmt(res.p_c) + "}, \\quad K_c = " + PRECISION.fmt(res.k_c);
        }

        double new_def = computeAngleDeficiency(ev_comp.angle_deg);
        res.summary_text = "✔ Compensated Loop @ s_d:  ∠Gc(s_d)G(s_d)H(s_d) = " + PRECISION.fmt(ev_comp.angle_deg) +
                           "°  (|Δθ| = " + PRECISION.fmt(std::abs(new_def)) + "°)  •  Required Gain Kc = " +
                           PRECISION.fmt(res.k_c) + warn_note;

        comp_gc_math_w->setLatex(QString::fromStdString(res.gc_latex));
        comp_steps_math_w->setLatex(QString::fromStdString(res.steps_latex));
        comp_verdict_lbl->setStyleSheet(warn_note.empty()
            ? "color: #a7f3d0; font-family: Monospace; font-size: 11px; font-weight: bold; border:none;"
            : "color: #fde68a; font-family: Monospace; font-size: 11px; font-weight: bold; border:none;");
        comp_verdict_lbl->setText(QString::fromStdString(res.summary_text));
        if (comp_apply_btn) comp_apply_btn->setEnabled(true);
        last_comp_res = res;
    }

    QWidget* buildFeedbackAndTransferFunctionPage() {
        auto* page = new QWidget();
        auto* pv = new QVBoxLayout(page);
        pv->setContentsMargins(0, 0, 0, 0);
        pv->setSpacing(8);

        auto* top_card = makeCard();
        auto* top_v = new QVBoxLayout(top_card);
        top_v->setContentsMargins(10, 6, 10, 6);
        top_v->setSpacing(6);

        // Row 1: Feedback Path Mode
        auto* fb_row = new QHBoxLayout();
        auto* fb_lbl = new QLabel("Feedback Path Mode:");
        fb_lbl->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border:none;").arg(Theme::ACCENT_ZERO));

        fb_unity_chk  = new QCheckBox("Unity Feedback H(s) = 1");
        fb_custom_chk = new QCheckBox("Custom Non-Unity Feedback H(s) = Kh · Num_H(s) / Den_H(s)");
        fb_unity_chk->setChecked(model->unity_feedback_s);
        fb_custom_chk->setChecked(!model->unity_feedback_s);
        fb_unity_chk->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px;").arg(Theme::ACCENT_PID));
        fb_custom_chk->setStyleSheet("color: #c084fc; font-weight: bold; font-size: 11px;");

        auto* reset_h_btn = makeActionBtn("Reset H(s) to Unity (1)", Theme::TEXT_PRIMARY, Theme::BG_INPUT);
        fb_row->addWidget(fb_lbl);
        fb_row->addSpacing(8);
        fb_row->addWidget(fb_unity_chk);
        fb_row->addSpacing(12);
        fb_row->addWidget(fb_custom_chk);
        fb_row->addStretch();
        fb_row->addWidget(reset_h_btn);
        top_v->addLayout(fb_row);

        // Row 2: Controller Type C(s) & Gains
        auto* ctrl_row = new QHBoxLayout();
        auto* ctrl_lbl = new QLabel("Controller Type C(s):");
        ctrl_lbl->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border:none;").arg(Theme::ACCENT_PID));

        ctrl_p_chk    = new QCheckBox("P   [Kp]");
        ctrl_pi_chk   = new QCheckBox("PI   [Kp + Ki/s]");
        ctrl_pd_chk   = new QCheckBox("PD   [Kp + Kd·s]");
        ctrl_pid_chk  = new QCheckBox("PID   [Kp + Ki/s + Kd·s]");
        ctrl_none_chk = new QCheckBox("None   [C(s)=1]");

        active_ctrl_type = !model->pid_enabled ? "None" :
            ((std::abs(model->ki) > 1e-7 && std::abs(model->kd) > 1e-7) ? "PID" :
             (std::abs(model->ki) > 1e-7 ? "PI" : (std::abs(model->kd) > 1e-7 ? "PD" : "P")));

        for (auto* cb : {ctrl_p_chk, ctrl_pi_chk, ctrl_pd_chk, ctrl_pid_chk, ctrl_none_chk}) {
            cb->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; font-size: 11px;").arg(Theme::TEXT_PRIMARY));
        }

        fb_kp_lbl = new QLabel("Kp:"); fb_kp_lbl->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border:none;").arg(Theme::ACCENT_ZERO));
        fb_kp_edit = makeDarkEntry(QString::number(model->kp, 'g', 4), 52);
        fb_ki_lbl = new QLabel("Ki:"); fb_ki_lbl->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border:none;").arg(Theme::ACCENT_ZERO));
        fb_ki_edit = makeDarkEntry(QString::number(model->ki, 'g', 4), 52);
        fb_kd_lbl = new QLabel("Kd:"); fb_kd_lbl->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border:none;").arg(Theme::ACCENT_ZERO));
        fb_kd_edit = makeDarkEntry(QString::number(model->kd, 'g', 4), 52);

        ctrl_row->addWidget(ctrl_lbl);
        ctrl_row->addSpacing(6);
        ctrl_row->addWidget(ctrl_p_chk);
        ctrl_row->addWidget(ctrl_pi_chk);
        ctrl_row->addWidget(ctrl_pd_chk);
        ctrl_row->addWidget(ctrl_pid_chk);
        ctrl_row->addWidget(ctrl_none_chk);
        ctrl_row->addStretch();
        ctrl_row->addWidget(fb_kp_lbl); ctrl_row->addWidget(fb_kp_edit);
        ctrl_row->addWidget(fb_ki_lbl); ctrl_row->addWidget(fb_ki_edit);
        ctrl_row->addWidget(fb_kd_lbl); ctrl_row->addWidget(fb_kd_edit);
        top_v->addLayout(ctrl_row);
        pv->addWidget(top_card);

        auto* split = new QSplitter(Qt::Horizontal);
        pv->addWidget(split, 1);

        // Left Column
        auto* left_w = new QWidget();
        auto* left_v = new QVBoxLayout(left_w);
        left_v->setContentsMargins(0, 0, 4, 0);
        left_v->setSpacing(6);

        // 1. Feedback Path H(s) Card
        auto* h_card = makeCard();
        auto* h_l = new QVBoxLayout(h_card);
        h_l->setContentsMargins(10, 6, 10, 6);
        auto* h_hdr = new QHBoxLayout();
        auto* h_title = new QLabel("Feedback Path  H(s) = Kh · Num_H(s) / Den_H(s)");
        h_title->setStyleSheet("color: #c084fc; font-weight: bold; font-size: 11px; border:none;");
        auto* solve_h_btn = makeActionBtn("Solve & Apply H(s) ➔", "#0b0e14", Theme::ACCENT_PID);
        h_hdr->addWidget(h_title); h_hdr->addStretch(); h_hdr->addWidget(solve_h_btn);
        h_l->addLayout(h_hdr);

        auto* h_grid = new QHBoxLayout();
        auto* nh_lbl = new QLabel("Num_H(s):"); nh_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; border:none;").arg(Theme::ACCENT_ZERO));
        num_h_edit = makeDarkEntry(QString::fromStdString(model->h_num_str));
        auto* dh_lbl = new QLabel("Den_H(s):"); dh_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; border:none;").arg(Theme::ACCENT_POLE));
        den_h_edit = makeDarkEntry(QString::fromStdString(model->h_den_str));
        auto* kh_lbl = new QLabel("Kh:"); kh_lbl->setStyleSheet("color: #94a3b8; font-family: Monospace; font-weight: bold; border:none;");
        kh_edit = makeDarkEntry(QString::number(model->h_gain, 'g', 4), 48);
        h_grid->addWidget(nh_lbl); h_grid->addWidget(num_h_edit, 1);
        h_grid->addWidget(dh_lbl); h_grid->addWidget(den_h_edit, 1);
        h_grid->addWidget(kh_lbl); h_grid->addWidget(kh_edit);
        h_l->addLayout(h_grid);

        h_status_lbl = new QLabel("✔ H(s) Solved");
        h_status_lbl->setStyleSheet("color: #94a3b8; font-size: 10px; border:none;");
        h_l->addWidget(h_status_lbl);

        h_math_w = new MathFormulaWidget("", QColor("#c084fc"), QColor(Theme::BG_INPUT), 10);
        h_l->addWidget(h_math_w);
        left_v->addWidget(h_card);

        // 2. H(s) Poles & Zeros Cards
        auto* hpz_row = new QHBoxLayout();
        h_poles_card = new PoleZeroEditorCard("H(s) Poles (×)", Theme::ACCENT_POLE, -1.0);
        h_zeros_card = new PoleZeroEditorCard("H(s) Zeros (○)", Theme::ACCENT_ZERO, -2.0);
        h_poles_card->peer_card = h_zeros_card;
        h_zeros_card->peer_card = h_poles_card;
        h_poles_card->syncHeightWithPeer();
        hpz_row->addWidget(h_poles_card, 1);
        hpz_row->addWidget(h_zeros_card, 1);
        left_v->addLayout(hpz_row);

        // 3. Forward Plant G(s) (Synced) Card
        auto* g_card = makeCard();
        auto* g_l = new QVBoxLayout(g_card);
        g_l->setContentsMargins(10, 6, 10, 6);
        auto* g_hdr = new QHBoxLayout();
        auto* g_title = new QLabel("Forward Plant  G(s) = K · Num_G(s) / Den_G(s)  (Synced)");
        g_title->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border:none;").arg(Theme::ACCENT_ZERO));
        auto* upd_g_btn = makeActionBtn("Update G(s) ➔", "#0b0e14", Theme::ACCENT_PID);
        g_hdr->addWidget(g_title); g_hdr->addStretch(); g_hdr->addWidget(upd_g_btn);
        g_l->addLayout(g_hdr);

        auto* g_grid = new QHBoxLayout();
        auto* ng_lbl = new QLabel("Num_G(s):"); ng_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; border:none;").arg(Theme::ACCENT_ZERO));
        num_g_edit = makeDarkEntry(QString::fromStdString(formatPolynomialFromRoots(model->zeros, "s")));
        auto* dg_lbl = new QLabel("Den_G(s):"); dg_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; border:none;").arg(Theme::ACCENT_POLE));
        den_g_edit = makeDarkEntry(QString::fromStdString(formatPolynomialFromRoots(model->poles, "s")));
        auto* kg_lbl = new QLabel("K:"); kg_lbl->setStyleSheet("color: #94a3b8; font-family: Monospace; font-weight: bold; border:none;");
        kg_edit = makeDarkEntry(QString::number(model->plant_gain, 'g', 4), 48);
        g_grid->addWidget(ng_lbl); g_grid->addWidget(num_g_edit, 1);
        g_grid->addWidget(dg_lbl); g_grid->addWidget(den_g_edit, 1);
        g_grid->addWidget(kg_lbl); g_grid->addWidget(kg_edit);
        g_l->addLayout(g_grid);

        g_math_w = new MathFormulaWidget("", QColor(Theme::ACCENT_ZERO), QColor(Theme::BG_INPUT), 10);
        c_math_w = new MathFormulaWidget("", QColor(Theme::ACCENT_PID), QColor(Theme::BG_INPUT), 10);
        g_l->addWidget(g_math_w);
        g_l->addWidget(c_math_w);
        left_v->addWidget(g_card);

        // Right Column: Resulting Closed-Loop Transfer Function T(s) = Y(s)/R(s)
        auto* right_card = makeCard();
        auto* right_v = new QVBoxLayout(right_card);
        right_v->setContentsMargins(12, 8, 12, 8);
        right_v->setSpacing(8);

        auto* r_title = new QLabel("Resulting Closed-Loop Transfer Function  T(s) = Y(s) / R(s)");
        r_title->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 13px; border:none;").arg(Theme::ACCENT_PID));
        right_v->addWidget(r_title);

        // Box 1: Symbolic Closed-Loop T(s)
        auto* sym_box = makeCard();
        sym_box->setStyleSheet(QString("QFrame { background-color: %1; border: 1px solid #a855f7; border-radius: 6px; }").arg(Theme::BG_INPUT));
        auto* sym_l = new QVBoxLayout(sym_box);
        auto* sym_t = new QLabel("1. SYMBOLIC CLOSED-LOOP T(s)  (In Terms of Selected Controller Gains Kp, Ki, Kd)");
        sym_t->setStyleSheet("color: #c084fc; font-weight: bold; font-size: 10px; border:none;");
        t_sym_math_w = new MathFormulaWidget("", QColor("#c084fc"), QColor(Theme::BG_INPUT), 11);
        sym_l->addWidget(sym_t);
        sym_l->addWidget(t_sym_math_w);

        auto* sym_grid = new QGridLayout();
        auto* nts_l = new QLabel("Num_T(s):"); nts_l->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; border:none;").arg(Theme::ACCENT_ZERO));
        num_t_sym_edit = makeDarkEntry(); num_t_sym_edit->setReadOnly(true);
        auto* dts_l = new QLabel("Den_T(s):"); dts_l->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; border:none;").arg(Theme::ACCENT_POLE));
        den_t_sym_edit = makeDarkEntry(); den_t_sym_edit->setReadOnly(true);
        sym_grid->addWidget(nts_l, 0, 0); sym_grid->addWidget(num_t_sym_edit, 0, 1);
        sym_grid->addWidget(dts_l, 1, 0); sym_grid->addWidget(den_t_sym_edit, 1, 1);
        sym_l->addLayout(sym_grid);
        right_v->addWidget(sym_box);

        // Box 2: Evaluated Numerical Closed-Loop T(s)
        auto* ev_box = makeCard();
        ev_box->setStyleSheet(QString("QFrame { background-color: %1; border: 1px solid %2; border-radius: 6px; }").arg(Theme::BG_INPUT, Theme::BORDER_INPUT));
        auto* ev_l = new QVBoxLayout(ev_box);
        auto* ev_t = new QLabel("2. EVALUATED NUMERICAL CLOSED-LOOP T(s)  (With Current Kp, Ki, Kd Values Plugged In)");
        ev_t->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 10px; border:none;").arg(Theme::ACCENT_ZERO));
        t_eval_math_w = new MathFormulaWidget("", QColor(Theme::ACCENT_ZERO), QColor(Theme::BG_INPUT), 11);
        ev_l->addWidget(ev_t);
        ev_l->addWidget(t_eval_math_w);

        auto* ev_grid = new QGridLayout();
        auto* nte_l = new QLabel("Eval Num_T(s):"); nte_l->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; border:none;").arg(Theme::ACCENT_ZERO));
        num_t_eval_edit = makeDarkEntry(); num_t_eval_edit->setReadOnly(true);
        auto* dte_l = new QLabel("Eval Den_T(s):"); dte_l->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; border:none;").arg(Theme::ACCENT_POLE));
        den_t_eval_edit = makeDarkEntry(); den_t_eval_edit->setReadOnly(true);
        ev_grid->addWidget(nte_l, 0, 0); ev_grid->addWidget(num_t_eval_edit, 0, 1);
        ev_grid->addWidget(dte_l, 1, 0); ev_grid->addWidget(den_t_eval_edit, 1, 1);
        ev_l->addLayout(ev_grid);
        right_v->addWidget(ev_box);

        // Box 3: Open-Loop Return Ratio L(s) & Closed-Loop Poles/Zeros
        auto* ol_box = makeCard();
        ol_box->setStyleSheet(QString("QFrame { background-color: %1; border: 1px solid %2; border-radius: 6px; }").arg(Theme::BG_INPUT, Theme::BORDER_INPUT));
        auto* ol_l = new QVBoxLayout(ol_box);
        auto* ol_t = new QLabel("3. OPEN-LOOP RETURN RATIO  L(s) = C(s)G(s)H(s)  &  CLOSED-LOOP POLES / ZEROS");
        ol_t->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 10px; border:none;").arg(Theme::ACCENT_PID));
        l_open_math_w = new MathFormulaWidget("", QColor(Theme::ACCENT_PID), QColor(Theme::BG_INPUT), 11);
        cl_telemetry_lbl = new QLabel();
        cl_telemetry_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 11px; font-weight: bold; border:none;").arg(Theme::TEXT_PRIMARY));
        ol_l->addWidget(ol_t);
        ol_l->addWidget(l_open_math_w);
        ol_l->addWidget(cl_telemetry_lbl);
        right_v->addWidget(ol_box, 1);

        split->addWidget(left_w);
        split->addWidget(right_card);
        split->setStretchFactor(0, 5);
        split->setStretchFactor(1, 6);

        // Connections
        connect(fb_unity_chk, &QCheckBox::clicked, this, [this]() {
            model->unity_feedback_s = true;
            fb_unity_chk->setChecked(true);
            fb_custom_chk->setChecked(false);
            refreshFeedbackPage();
            model->notify("feedback_dlg");
        });
        connect(fb_custom_chk, &QCheckBox::clicked, this, [this]() {
            model->unity_feedback_s = false;
            fb_unity_chk->setChecked(false);
            fb_custom_chk->setChecked(true);
            refreshFeedbackPage();
            model->notify("feedback_dlg");
        });
        connect(reset_h_btn, &QPushButton::clicked, this, [this]() {
            model->unity_feedback_s = true;
            model->h_poles.clear();
            model->h_zeros.clear();
            model->h_gain = 1.0;
            model->h_num_str = "1";
            model->h_den_str = "1";
            num_h_edit->setText("1");
            den_h_edit->setText("1");
            kh_edit->setText("1");
            refreshFeedbackPage();
            model->notify("feedback_dlg");
        });

        auto setCtrlMode = [this](const std::string& m) {
            active_ctrl_type = m;
            model->pid_enabled = (m != "None");
            refreshFeedbackPage();
            model->notify("feedback_dlg");
        };
        connect(ctrl_p_chk,    &QCheckBox::clicked, this, [setCtrlMode]() { setCtrlMode("P"); });
        connect(ctrl_pi_chk,   &QCheckBox::clicked, this, [setCtrlMode]() { setCtrlMode("PI"); });
        connect(ctrl_pd_chk,   &QCheckBox::clicked, this, [setCtrlMode]() { setCtrlMode("PD"); });
        connect(ctrl_pid_chk,  &QCheckBox::clicked, this, [setCtrlMode]() { setCtrlMode("PID"); });
        connect(ctrl_none_chk, &QCheckBox::clicked, this, [setCtrlMode]() { setCtrlMode("None"); });

        for (auto* ed : {fb_kp_edit, fb_ki_edit, fb_kd_edit}) {
            connect(ed, &QLineEdit::editingFinished, this, [this]() {
                if (updating) return;
                model->kp = parseNumericInput(fb_kp_edit->text().toStdString(), model->kp);
                model->ki = parseNumericInput(fb_ki_edit->text().toStdString(), model->ki);
                model->kd = parseNumericInput(fb_kd_edit->text().toStdString(), model->kd);
                (*input_map)["kp"] = model->kp;
                (*input_map)["ki"] = model->ki;
                (*input_map)["kd"] = model->kd;
                refreshFeedbackPage();
                model->notify("feedback_dlg");
            });
        }

        auto applyHPoly = [this]() {
            try {
                model->h_num_str = num_h_edit->text().toStdString();
                model->h_den_str = den_h_edit->text().toStdString();
                auto pn = parsePolynomialInput(model->h_num_str);
                auto pd = parsePolynomialInput(model->h_den_str);
                model->h_zeros = pn.roots;
                model->h_poles = pd.roots;
                model->h_gain  = parseNumericInput(kh_edit->text().toStdString(), 1.0);
                model->unity_feedback_s = false;
                refreshFeedbackPage();
                model->notify("feedback_dlg");
            } catch (const std::exception& e) {
                h_status_lbl->setText(QString("⚠ H(s) Error: %1").arg(e.what()));
            }
        };
        connect(solve_h_btn, &QPushButton::clicked, this, applyHPoly);
        connect(num_h_edit, &QLineEdit::returnPressed, this, applyHPoly);
        connect(den_h_edit, &QLineEdit::returnPressed, this, applyHPoly);
        connect(kh_edit,    &QLineEdit::returnPressed, this, applyHPoly);

        h_poles_card->onValuesChanged = [this]() {
            if (updating) return;
            model->h_poles = h_poles_card->getValues();
            model->h_den_str = formatPolynomialFromRoots(model->h_poles, "s");
            refreshEvaluation();
            refreshFeedbackPage();
            model->notify("design_dialog");
        };

        h_zeros_card->onValuesChanged = [this]() {
            if (updating) return;
            model->h_zeros = h_zeros_card->getValues();
            model->h_num_str = formatPolynomialFromRoots(model->h_zeros, "s");
            refreshEvaluation();
            refreshFeedbackPage();
            model->notify("design_dialog");
        };

        auto applyGPoly = [this]() {
            try {
                auto pn = parsePolynomialInput(num_g_edit->text().toStdString());
                auto pd = parsePolynomialInput(den_g_edit->text().toStdString());
                model->zeros = pn.roots;
                model->poles = pd.roots;
                model->plant_gain = parseNumericInput(kg_edit->text().toStdString(), 1.0);
                refreshFeedbackPage();
                refreshEvaluation();
                model->notify("feedback_dlg");
            } catch (...) {}
        };
        connect(upd_g_btn,  &QPushButton::clicked, this, applyGPoly);
        connect(num_g_edit, &QLineEdit::returnPressed, this, applyGPoly);
        connect(den_g_edit, &QLineEdit::returnPressed, this, applyGPoly);
        connect(kg_edit,    &QLineEdit::returnPressed, this, applyGPoly);

        return page;
    }

    QWidget* buildKeepChangeSynthesizerPage() {
        auto* page = new QWidget();
        auto* main_l = new QVBoxLayout(page);
        main_l->setContentsMargins(0, 0, 0, 0);
        main_l->setSpacing(8);

        auto* preset_card = makeCard();
        auto* pr_v = new QVBoxLayout(preset_card);
        pr_v->setContentsMargins(10, 6, 10, 6);
        pr_v->setSpacing(6);

        auto* pr_top = new QHBoxLayout();
        auto* pr_lbl = new QLabel("Quick Setup:");
        pr_lbl->setStyleSheet("color: #94a3b8; font-weight: bold; font-size: 10px; border:none;");
        pr_top->addWidget(pr_lbl);

        for (const auto& [btn_txt, pat] : std::vector<std::pair<QString, std::string>>{
            {"P: Change Kp (%OS)", "p_os"},
            {"PD: Keep Kp, Change Kd (%OS)", "pd_kd"},
            {"PD: Keep Kd, Change Kp (%OS)", "pd_kp"},
            {"PD: Change Kp & Kd (%OS + Ts)", "pd_both"},
            {"PI: Keep Kp, Change Ki (%OS)", "pi_ki"},
            {"PID: Change Kp, Ki, Kd (%OS + Ts)", "pid_all"}
        }) {
            auto* b = makeActionBtn(btn_txt, Theme::TEXT_PRIMARY);
            connect(b, &QPushButton::clicked, this, [this, pat]() { applyQuickPattern(pat); });
            pr_top->addWidget(b);
        }
        pr_top->addStretch();
        pr_v->addLayout(pr_top);

        auto* pr_bot = new QHBoxLayout();
        show_all_calcs_chk = new QCheckBox("Show All Step-by-Step Calculations for 'Changed' Parameters");
        show_all_calcs_chk->setChecked(false);
        show_all_calcs_chk->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px;").arg(Theme::ACCENT_ZERO));

        auto* kmax_lbl = new QLabel("Max K-Slider Endpoint:");
        kmax_lbl->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border:none;").arg(Theme::ACCENT_PID));
        max_k_edit = makeDarkEntry(QString::number(model->max_k_slider, 'g', 5), 65);

        auto* design_btn = makeActionBtn("✔ Design & Apply Controller ➔", "#0b0e14", Theme::ACCENT_PID);

        pr_bot->addWidget(show_all_calcs_chk);
        pr_bot->addStretch();
        pr_bot->addWidget(kmax_lbl);
        pr_bot->addWidget(max_k_edit);
        pr_bot->addSpacing(10);
        pr_bot->addWidget(design_btn);
        pr_v->addLayout(pr_bot);
        main_l->addWidget(preset_card);

        auto* tbl_scroll = new QScrollArea();
        tbl_scroll->setWidgetResizable(true);
        tbl_scroll->setStyleSheet(QString("background-color: %1; border: 1px solid %2; border-radius: 6px;").arg(Theme::BG_PANEL, Theme::BORDER_PANEL));
        auto* tbl_w = new QWidget();
        auto* grid = new QGridLayout(tbl_w);
        grid->setContentsMargins(10, 8, 10, 8);
        grid->setVerticalSpacing(4);
        grid->setHorizontalSpacing(10);

        const std::vector<QString> headers = {
            "Mode (Click)", "Parameter", "Target / Kept Value", "Solved Value", "Role & Status", "Calculation (Optional)"
        };
        for (int c = 0; c < static_cast<int>(headers.size()); ++c) {
            auto* hl = new QLabel(headers[c]);
            hl->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border:none;").arg(Theme::ACCENT_ZERO));
            grid->addWidget(hl, 0, c);
        }

        const auto& metas = ParameterMatrixEngine::metaList();
        for (int r = 0; r < static_cast<int>(metas.size()); ++r) {
            const auto& m = metas[r];
            int main_row = r * 2 + 1;
            int calc_row = r * 2 + 2;

            bool is_lk = (*lock_map)[m.key];
            auto* lk_b = new QPushButton(is_lk ? "🔒 KEEP" : "🔄 CHANGE");
            lk_b->setCursor(Qt::PointingHandCursor);
            lk_b->setFixedWidth(105);
            lock_btns[m.key] = lk_b;

            QString unit_s = m.unit.isEmpty() ? "" : QString(" (%1)").arg(m.unit);
            auto* name_l = new QLabel(m.name + unit_s);
            name_l->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border:none;").arg(Theme::TEXT_PRIMARY));
            name_l->setToolTip(m.desc);

            auto* ed = makeDarkEntry(QString::number((*input_map)[m.key], 'g', 5), 95);
            val_edits[m.key] = ed;

            auto* sol_l = new QLabel("—");
            sol_l->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; font-size: 11px; border:none;").arg(Theme::ACCENT_ZERO));
            solved_lbls[m.key] = sol_l;

            auto* note_l = new QLabel("—");
            note_l->setStyleSheet("color: #94a3b8; font-size: 10px; border:none;");
            note_lbls[m.key] = note_l;

            auto* calc_btn = new QPushButton("▶ Show Calc");
            calc_btn->setCursor(Qt::PointingHandCursor);
            calc_btn->setFixedWidth(105);
            calc_toggle_btns[m.key] = calc_btn;
            calc_expanded[m.key] = false;

            auto* drawer = new QFrame();
            drawer->setStyleSheet(QString("QFrame { background-color: %1; border-left: 3px solid %2; border-radius: 4px; }")
                                  .arg(Theme::BG_INPUT, Theme::ACCENT_ZERO));
            auto* dr_l = new QHBoxLayout(drawer);
            dr_l->setContentsMargins(10, 4, 10, 4);
            auto* dr_tag = new QLabel("Step-by-Step Derivation:");
            dr_tag->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border:none;").arg(Theme::ACCENT_ZERO));
            auto* dr_math = new MathFormulaWidget("", QColor(Theme::ACCENT_ZERO), QColor(Theme::BG_INPUT), 10);
            dr_l->addWidget(dr_tag);
            dr_l->addWidget(dr_math, 1);
            drawer->setVisible(false);

            calc_drawer_frames[m.key] = drawer;
            calc_drawer_maths[m.key]  = dr_math;

            grid->addWidget(lk_b,     main_row, 0);
            grid->addWidget(name_l,   main_row, 1);
            grid->addWidget(ed,       main_row, 2);
            grid->addWidget(sol_l,    main_row, 3);
            grid->addWidget(note_l,   main_row, 4);
            grid->addWidget(calc_btn, main_row, 5);
            grid->addWidget(drawer,   calc_row, 1, 1, 5);

            std::string key_cp = m.key;
            connect(lk_b, &QPushButton::clicked, this, [this, key_cp]() {
                (*lock_map)[key_cp] = !(*lock_map)[key_cp];
                if ((*lock_map)[key_cp]) {
                    (*input_map)[key_cp] = last_analysis.solved[key_cp];
                    updating = true;
                    val_edits[key_cp]->setText(QString::number((*input_map)[key_cp], 'g', 5));
                    updating = false;
                }
                refreshEvaluation();
            });
            connect(ed, &QLineEdit::textEdited, this, [this, key_cp, ed]() {
                if (updating) return;
                (*input_map)[key_cp] = parseNumericInput(ed->text().toStdString(), 0.0);
                (*lock_map)[key_cp] = true;
                refreshEvaluation();
            });
            connect(calc_btn, &QPushButton::clicked, this, [this, key_cp]() {
                calc_expanded[key_cp] = !calc_expanded[key_cp];
                updateRowCalcVisibility(key_cp);
            });
        }
        tbl_scroll->setWidget(tbl_w);
        main_l->addWidget(tbl_scroll, 1);

        verdict_banner = new QFrame();
        auto* vb_l = new QVBoxLayout(verdict_banner);
        vb_l->setContentsMargins(12, 8, 12, 8);
        verdict_title = new QLabel("✔ POSSIBLE & SOLVED");
        verdict_desc  = new QLabel();
        verdict_desc->setWordWrap(true);

        bottom_formula_box = new QFrame();
        bottom_formula_box->setStyleSheet("border: none;");
        auto* bf_l = new QVBoxLayout(bottom_formula_box);
        bf_l->setContentsMargins(0, 4, 0, 0);
        auto* f_hdr = new QLabel("Primary Controller Synthesis Equations:");
        f_hdr->setStyleSheet("color: #94a3b8; font-size: 10px; font-weight: bold; border: none;");
        formula_math_w = new MathFormulaWidget("", QColor(Theme::ACCENT_ZERO), QColor(Theme::BG_INPUT), 11);
        bf_l->addWidget(f_hdr);
        bf_l->addWidget(formula_math_w);
        bottom_formula_box->setVisible(false);

        vb_l->addWidget(verdict_title);
        vb_l->addWidget(verdict_desc);
        vb_l->addWidget(bottom_formula_box);
        main_l->addWidget(verdict_banner);

        connect(show_all_calcs_chk, &QCheckBox::toggled, this, [this](bool checked) {
            for (const auto& m : ParameterMatrixEngine::metaList()) {
                calc_expanded[m.key] = checked && !(*lock_map)[m.key];
                updateRowCalcVisibility(m.key);
            }
            bottom_formula_box->setVisible(checked);
        });

        connect(max_k_edit, &QLineEdit::editingFinished, this, [this]() {
            double mk = std::max(1.0, parseNumericInput(max_k_edit->text().toStdString(), 100.0));
            model->max_k_slider = mk;
            if (onMaxKChanged) onMaxKChanged(mk);
        });

        connect(design_btn, &QPushButton::clicked, this, [this]() {
            double mk = std::max(1.0, parseNumericInput(max_k_edit->text().toStdString(), 100.0));
            model->max_k_slider = mk;
            if (onMaxKChanged) onMaxKChanged(mk);
            refreshEvaluation();
            if (onApplyDesign) onApplyDesign(last_analysis);
        });

        return page;
    }

    void updateRowCalcVisibility(const std::string& k) {
        bool is_lk = (*lock_map)[k];
        auto* btn = calc_toggle_btns[k];
        auto* dr  = calc_drawer_frames[k];
        if (is_lk) {
            btn->setText("🔒 Kept Value");
            btn->setEnabled(false);
            btn->setStyleSheet(QString("QPushButton { background-color: %1; color: #64748b; border: 1px solid %2; border-radius: 4px; padding: 3px 6px; font-size: 10px; }")
                               .arg(Theme::BG_INPUT, Theme::BORDER_INPUT));
            dr->setVisible(false);
        } else {
            btn->setEnabled(true);
            bool exp = calc_expanded[k];
            btn->setText(exp ? "▼ Hide Calc" : "▶ Show Calc");
            btn->setStyleSheet(QString("QPushButton { background-color: %1; color: %2; border: 1px solid %3; border-radius: 4px; padding: 3px 6px; font-weight: bold; font-size: 10px; }")
                               .arg(exp ? "#1e3a8a" : Theme::BG_INPUT,
                                    exp ? "#ffffff" : Theme::ACCENT_ZERO,
                                    Theme::BORDER_INPUT));
            dr->setVisible(exp);
        }
    }

public:
    void refreshFeedbackPage() {
        updating = true;
        fb_unity_chk->setChecked(model->unity_feedback_s);
        fb_custom_chk->setChecked(!model->unity_feedback_s);

        ctrl_p_chk->setChecked(active_ctrl_type == "P");
        ctrl_pi_chk->setChecked(active_ctrl_type == "PI");
        ctrl_pd_chk->setChecked(active_ctrl_type == "PD");
        ctrl_pid_chk->setChecked(active_ctrl_type == "PID");
        ctrl_none_chk->setChecked(active_ctrl_type == "None");

        bool show_kp = (active_ctrl_type != "None");
        bool show_ki = (active_ctrl_type == "PI" || active_ctrl_type == "PID");
        bool show_kd = (active_ctrl_type == "PD" || active_ctrl_type == "PID");
        fb_kp_lbl->setVisible(show_kp); fb_kp_edit->setVisible(show_kp);
        fb_ki_lbl->setVisible(show_ki); fb_ki_edit->setVisible(show_ki);
        fb_kd_lbl->setVisible(show_kd); fb_kd_edit->setVisible(show_kd);

        fb_kp_edit->setText(QString::number(model->kp, 'g', 4));
        fb_ki_edit->setText(QString::number(model->ki, 'g', 4));
        fb_kd_edit->setText(QString::number(model->kd, 'g', 4));

        h_poles_card->setValues(model->h_poles);
        h_zeros_card->setValues(model->h_zeros);
        num_h_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->h_zeros, "s")));
        den_h_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->h_poles, "s")));
        kh_edit->setText(QString::number(model->h_gain, 'g', 4));

        num_g_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->zeros, "s")));
        den_g_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->poles, "s")));
        kg_edit->setText(QString::number(model->plant_gain, 'g', 4));
        updating = false;

        if (model->unity_feedback_s) {
            h_status_lbl->setText("✔ Unity Feedback Active: H(s) = 1");
            h_math_w->setLatex("H(s) = 1");
        } else {
            std::string hp_s, hz_s;
            for (size_t i = 0; i < model->h_poles.size(); ++i) hp_s += (i ? ", " : "") + PRECISION.fmtComplex(model->h_poles[i]);
            for (size_t i = 0; i < model->h_zeros.size(); ++i) hz_s += (i ? ", " : "") + PRECISION.fmtComplex(model->h_zeros[i]);
            h_status_lbl->setText(QString("✔ H(s) Solved — Poles: [%1] • Zeros: [%2] (Kh = %3)")
                .arg(hp_s.empty() ? "None" : QString::fromStdString(hp_s))
                .arg(hz_s.empty() ? "None" : QString::fromStdString(hz_s))
                .arg(model->h_gain));
            h_math_w->setLatex(QString::fromStdString(formatTransferFunctionLatex(model->h_poles, model->h_zeros, model->h_gain, "s", "H")));
        }

        g_math_w->setLatex(QString::fromStdString(formatTransferFunctionLatex(model->poles, model->zeros, model->plant_gain, "s", "G")));

        double eff_kp = show_kp ? model->kp : 1.0;
        double eff_ki = show_ki ? model->ki : 0.0;
        double eff_kd = show_kd ? model->kd : 0.0;

        if (active_ctrl_type == "None") {
            c_math_w->setLatex("C(s) = 1 \\quad (\\mathrm{Uncompensated})");
        } else if (active_ctrl_type == "P") {
            c_math_w->setLatex(QString("C(s) = K_p = %1").arg(eff_kp));
        } else if (active_ctrl_type == "PD") {
            c_math_w->setLatex(QString("C(s) = K_p + K_d s = %1 + %2 s").arg(eff_kp).arg(eff_kd));
        } else if (active_ctrl_type == "PI") {
            c_math_w->setLatex(QString("C(s) = K_p + \\frac{K_i}{s} = \\frac{%1 s + %2}{s}").arg(eff_kp).arg(eff_ki));
        } else {
            c_math_w->setLatex(QString("C(s) = K_p + \\frac{K_i}{s} + K_d s = \\frac{%1 s^2 + %2 s + %3}{s}").arg(eff_kd).arg(eff_kp).arg(eff_ki));
        }

        auto [num_g, den_g] = ComplexTransferFunctionSimulator::buildPlantPolynomials(model->poles, model->zeros, model->plant_gain);
        std::vector<Complex> num_h = {Complex(1.0, 0.0)}, den_h = {Complex(1.0, 0.0)};
        if (!model->unity_feedback_s) {
            std::tie(num_h, den_h) = ComplexTransferFunctionSimulator::buildPlantPolynomials(model->h_poles, model->h_zeros, model->h_gain);
        }

        std::vector<Complex> num_c, den_c;
        if (active_ctrl_type == "None") {
            num_c = {Complex(1.0, 0.0)}; den_c = {Complex(1.0, 0.0)};
        } else if (active_ctrl_type == "P") {
            num_c = {Complex(eff_kp, 0.0)}; den_c = {Complex(1.0, 0.0)};
        } else if (active_ctrl_type == "PD") {
            num_c = {Complex(eff_kd, 0.0), Complex(eff_kp, 0.0)}; den_c = {Complex(1.0, 0.0)};
        } else if (active_ctrl_type == "PI") {
            num_c = {Complex(eff_kp, 0.0), Complex(eff_ki, 0.0)}; den_c = {Complex(1.0, 0.0), Complex(0.0, 0.0)};
        } else {
            num_c = {Complex(eff_kd, 0.0), Complex(eff_kp, 0.0), Complex(eff_ki, 0.0)}; den_c = {Complex(1.0, 0.0), Complex(0.0, 0.0)};
        }

        auto num_cg = polyMul(num_c, num_g);
        auto den_cg = polyMul(den_c, den_g);
        auto num_t  = polyMul(num_cg, den_h);
        auto den_t  = polyAdd(polyMul(den_cg, den_h), polyMul(num_cg, num_h));
        auto num_l  = polyMul(num_cg, num_h);
        auto den_l  = polyMul(den_cg, den_h);

        std::string num_t_str = formatComplexPolyDesc(num_t, "s");
        std::string den_t_str = formatComplexPolyDesc(den_t, "s");
        std::string num_l_str = formatComplexPolyDesc(num_l, "s");
        std::string den_l_str = formatComplexPolyDesc(den_l, "s");

        t_sym_math_w->setLatex(QString::fromStdString(
            "T(s) = \\frac{C(s)G(s)}{1 + C(s)G(s)H(s)} = \\frac{" + num_t_str + "}{" + den_t_str + "}"));
        num_t_sym_edit->setText(QString::fromStdString(num_t_str));
        den_t_sym_edit->setText(QString::fromStdString(den_t_str));

        t_eval_math_w->setLatex(QString::fromStdString(
            "T(s)\\big|_{\\mathrm{eval}} = \\frac{" + num_t_str + "}{" + den_t_str + "}"));
        num_t_eval_edit->setText(QString::fromStdString(num_t_str));
        den_t_eval_edit->setText(QString::fromStdString(den_t_str));

        l_open_math_w->setLatex(QString::fromStdString(
            "L(s) = C(s)G(s)H(s) = \\frac{" + num_l_str + "}{" + den_l_str + "}"));

        auto cl_poles = solvePolynomialRoots(den_t);
        auto cl_zeros = solvePolynomialRoots(num_t);
        std::string clp_s, clz_s;
        for (size_t i = 0; i < cl_poles.size(); ++i) clp_s += (i ? ", " : "") + PRECISION.fmtComplex(cl_poles[i]);
        for (size_t i = 0; i < cl_zeros.size(); ++i) clz_s += (i ? ", " : "") + PRECISION.fmtComplex(cl_zeros[i]);

        double dc_gain = (std::abs(den_t.back()) > 1e-12) ? (num_t.back().real() / den_t.back().real()) : std::numeric_limits<double>::infinity();
        double sse_step = std::isfinite(dc_gain) ? (model->input_magnitude * (1.0 - dc_gain)) : 0.0;

        double dom_z = 0.0, dom_wn = 0.0;
        if (!cl_poles.empty()) {
            Complex dp = cl_poles[0];
            for (const auto& p : cl_poles) {
                if (std::abs(p.imag()) > 1e-4 && (std::abs(dp.imag()) <= 1e-4 || p.real() > dp.real())) dp = p;
            }
            dom_wn = std::abs(dp);
            dom_z  = (dom_wn > 1e-9) ? (-dp.real() / dom_wn) : 0.0;
        }

        cl_telemetry_lbl->setText(QString(
            "• Closed-Loop Poles of T(s) : [%1]\n"
            "• Closed-Loop Zeros of T(s) : [%2]\n"
            "• Closed-Loop DC Gain T(0)  : %3   |   Step S.S.E. (M=%4) : %5\n"
            "• Dominant Damping & ωn     : ζ = %6   |   ωn = %7 rad/s"
        ).arg(clp_s.empty() ? "None" : QString::fromStdString(clp_s))
         .arg(clz_s.empty() ? "None" : QString::fromStdString(clz_s))
         .arg(QString::fromStdString(PRECISION.fmt(dc_gain)))
         .arg(QString::fromStdString(PRECISION.fmt(model->input_magnitude)))
         .arg(QString::fromStdString(PRECISION.fmt(sse_step)))
         .arg(QString::fromStdString(PRECISION.fmt(dom_z)))
         .arg(QString::fromStdString(PRECISION.fmt(dom_wn))));
    }

    void applyQuickPattern(const std::string& pat) {
        for (auto& [k, v] : *lock_map) v = false;
        (*input_map)["kp"] = model->kp;
        (*input_map)["kd"] = model->kd;
        (*input_map)["ki"] = model->ki;

        if (pat == "p_os") {
            (*input_map)["kd"] = 0.0; (*input_map)["ki"] = 0.0;
            (*lock_map)["kd"] = true; (*lock_map)["ki"] = true; (*lock_map)["os_pct"] = true;
        } else if (pat == "pd_kd") {
            (*input_map)["ki"] = 0.0;
            (*lock_map)["kp"] = true; (*lock_map)["ki"] = true; (*lock_map)["os_pct"] = true;
        } else if (pat == "pd_kp") {
            (*input_map)["ki"] = 0.0;
            (*lock_map)["kd"] = true; (*lock_map)["ki"] = true; (*lock_map)["os_pct"] = true;
        } else if (pat == "pd_both") {
            (*input_map)["ki"] = 0.0;
            (*lock_map)["ki"] = true; (*lock_map)["os_pct"] = true; (*lock_map)["ts"] = true;
        } else if (pat == "pi_ki") {
            (*input_map)["kd"] = 0.0;
            (*lock_map)["kp"] = true; (*lock_map)["kd"] = true; (*lock_map)["os_pct"] = true;
        } else if (pat == "pid_all") {
            (*lock_map)["os_pct"] = true; (*lock_map)["ts"] = true;
        }
        updating = true;
        for (auto& [k, ed] : val_edits) ed->setText(QString::number((*input_map)[k], 'g', 5));
        updating = false;
        refreshEvaluation();
    }

    void refreshEvaluation() {
        last_analysis = ParameterMatrixEngine::evaluate(*lock_map, *input_map, model);
        for (auto& [k, btn] : lock_btns) {
            bool lk = (*lock_map)[k];
            btn->setText(lk ? "🔒 KEEP" : "🔄 CHANGE");
            btn->setStyleSheet(QString(
                "QPushButton { background-color: %1; color: %2; border: 1px solid %3; border-radius: 4px; padding: 4px 8px; font-family: Monospace; font-weight: bold; font-size: 10px; }"
            ).arg(lk ? Theme::ACCENT_PID : Theme::BG_KEY_ACCENT,
                  lk ? "#0b0e14" : "#ffffff",
                  Theme::BORDER_INPUT));
            val_edits[k]->setEnabled(lk);
            val_edits[k]->setStyleSheet(QString(
                "QLineEdit { background-color: %1; color: %2; border: 1px solid %3; border-radius: 4px; padding: 3px 6px; font-family: Monospace; font-weight: bold; }"
            ).arg(lk ? Theme::BG_INPUT : Theme::BG_PANEL,
                  lk ? Theme::ACCENT_PID : "#64748b",
                  lk ? Theme::ACCENT_PID : Theme::BORDER_INPUT));
        }
        for (auto& [k, sl] : solved_lbls) {
            double v = last_analysis.solved[k];
            sl->setText(QString::fromStdString(PRECISION.fmt(v)));
            sl->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; font-size: 11px; border:none;")
                              .arg((*lock_map)[k] ? Theme::ACCENT_PID : Theme::ACCENT_ZERO));
        }
        for (auto& [k, nl] : note_lbls) {
            nl->setText(QString::fromStdString(last_analysis.notes[k]));
        }
        for (auto& [k, mw] : calc_drawer_maths) {
            mw->setLatex(QString::fromStdString(last_analysis.step_by_step_latex[k]));
            updateRowCalcVisibility(k);
        }

        QString bg = last_analysis.feasible ? Theme::BANNER_OK_BG : Theme::BANNER_WARN_BG;
        QString bd = last_analysis.feasible ? Theme::BANNER_OK_BD : Theme::BANNER_WARN_BD;
        QString fg = last_analysis.feasible ? Theme::BANNER_OK_FG : Theme::BANNER_WARN_FG;

        verdict_banner->setStyleSheet(QString("QFrame { background-color: %1; border: 1.5px solid %2; border-radius: 6px; }").arg(bg, bd));
        verdict_title->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 12px; border:none;").arg(fg));
        verdict_desc->setStyleSheet(QString("color: %1; font-size: 10px; border:none;").arg(last_analysis.feasible ? "#a7f3d0" : "#fde68a"));

        verdict_title->setText(QString::fromStdString(last_analysis.headline));
        verdict_desc->setText(QString::fromStdString(last_analysis.explanation));
        formula_math_w->setLatex(QString::fromStdString(last_analysis.formulas_latex));
    }
};