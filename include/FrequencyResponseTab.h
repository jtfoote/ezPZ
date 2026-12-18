#pragma once
#include "BodeNyquistCanvas.h"
#include "DesignParametersDialog.h"


class FrequencyResponseTab : public QWidget {
    Q_OBJECT
public:
    SharedSystemModel* model;
    QLineEdit *num_edit, *den_edit, *gain_edit;
    QLabel *poly_title_lbl, *num_lbl, *den_lbl, *gain_lbl, *poly_status_lbl;
    CompensatorConfigCard* comp_card = nullptr;
    UnifiedDiscreteControllerCard* comp_z_card = nullptr;
    FeedbackConfigBar* fb_bar;
    MathFormulaWidget* tf_math_w;
    PoleZeroEditorCard *poles_card, *zeros_card;

    QComboBox* domain_combo;
    QCheckBox* include_pid_chk;
    QLineEdit *w_min_edit, *w_max_edit, *cursor_w_edit;

    // Target Gain (dB) / Phase (deg) Cursor Finder controls
    QComboBox* cursor_search_combo = nullptr;
    QLineEdit* cursor_search_edit = nullptr;
    QPushButton* cursor_search_btn = nullptr;
    QLabel* cursor_search_status = nullptr;
    std::vector<double> cursor_search_matches_;
    int cursor_search_idx_ = -1;
    int last_search_mode_ = -1;
    QString last_search_text_;

    QCheckBox *chk_asymp = nullptr, *chk_mirror = nullptr, *chk_marg = nullptr, *chk_ghost = nullptr, *chk_link_w = nullptr;

    QFrame* margin_banner;
    QLabel *banner_title, *banner_right, *banner_sub;
    QLabel *m_card1, *m_card2, *m_card3, *m_card4, *m_card5, *m_card6;
    QLabel *m_card5_title = nullptr, *m_card6_title = nullptr;

    // Card 4: Bode Gain K Designer & Paper-Plot 2nd-Order Estimator
    QFrame* bode_tools_card = nullptr;
    QComboBox* design_mode_combo = nullptr;
    QLineEdit* design_target_edit = nullptr;
    QPushButton* apply_k_btn = nullptr;
    QLabel* design_status_lbl = nullptr;
    MathFormulaWidget* design_math_w = nullptr;
    BodeGainDesignResult last_k_design;

    QComboBox* plot_w_mode_combo = nullptr;
    QLineEdit *plot_pm_edit = nullptr, *plot_bw_edit = nullptr;
    QLabel* plot_est_lbl = nullptr;

    std::map<std::string, bool> bode_dlg_locks_ = {
        {"kp", false}, {"kd", true}, {"ki", true}, {"os_pct", true},
        {"zeta", false}, {"wn", false}, {"ts", false}, {"tp", false},
        {"tr", false}, {"sigma_d", false}, {"omega_d", false}, {"ess", false}, {"rel_err_pct", false}
    };
    std::map<std::string, double> bode_dlg_inputs_ = {
        {"kp", 1.5}, {"kd", 0.0}, {"ki", 0.0}, {"os_pct", 20.0},
        {"zeta", 0.456}, {"wn", 5.48}, {"ts", 1.60}, {"tp", 0.64},
        {"tr", 0.34}, {"sigma_d", 2.50}, {"omega_d", 4.88}, {"ess", 0.20}, {"rel_err_pct", 20.0}
    };

    BodeNyquistCanvas* canvas;
    bool updating_ui = false;
    double num_scale_s_ = 1.0; // scalar inside Num(s), e.g. 10 in "10" or "10s + 20"
    double loop_k_s_    = 1.0; // separate multiplier in Gain K box (default 1)
    double num_scale_z_ = 1.0;
    double loop_k_z_    = 1.0;
    double base_wmin_exp_ = -2.0; // User's baseline sweep window restored on Fit View
    double base_wmax_exp_ =  2.0;

    explicit FrequencyResponseTab(SharedSystemModel* m, QWidget* parent = nullptr)
        : QWidget(parent), model(m)
    {
        auto* root_l = new QHBoxLayout(this);
        root_l->setContentsMargins(0, 0, 0, 0);
        auto* splitter = new QSplitter(Qt::Horizontal, this);
        root_l->addWidget(splitter);

        auto* left_w = new QWidget();
        auto* left_v = new QVBoxLayout(left_w);
        left_v->setContentsMargins(0, 0, 6, 0);
        left_v->setSpacing(6);

        // 1. Transfer Function Polynomial (Num / Den), Compensator Gc(s) & Feedback Editor Card
        auto* poly_card = makeCard();
        auto* poly_l = new QVBoxLayout(poly_card);
        poly_l->setContentsMargins(10, 6, 10, 6);
        poly_l->setSpacing(4);

        auto* poly_hdr = new QHBoxLayout();
        poly_title_lbl = new QLabel("1. Plant  G(s) = K · Num(s) / Den(s)");
        poly_title_lbl->setStyleSheet(QString("color: %1; font-weight: bold; border:none;").arg(Theme::ACCENT_ZERO));
        auto* solve_btn = makeActionBtn("Solve Zeros & Poles ➔", Theme::ACCENT_PID);
        solve_btn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        poly_hdr->addWidget(poly_title_lbl, 1);
        poly_hdr->addWidget(solve_btn);
        poly_l->addLayout(poly_hdr);

        auto* pgrid = new QGridLayout();
        pgrid->setHorizontalSpacing(6);
        pgrid->setVerticalSpacing(4);
        num_lbl = new QLabel("Num(s):");
        num_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; border:none;").arg(Theme::ACCENT_ZERO));
        num_edit = makeDarkEntry();
        num_edit->setMinimumWidth(50);

        den_lbl = new QLabel("Den(s):");
        den_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; border:none;").arg(Theme::ACCENT_POLE));
        den_edit = makeDarkEntry();
        den_edit->setMinimumWidth(50);

        gain_lbl = new QLabel("Gain K:");
        gain_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; border:none;").arg(Theme::TEXT_MUTED));
        gain_edit = makeDarkEntry("1.0", 55);

        poly_status_lbl = new QLabel("Enter polynomials (e.g. s^2+2s+2 or (s+1)(s+3)) and press Enter / Solve");
        poly_status_lbl->setWordWrap(true);
        poly_status_lbl->setStyleSheet(QString("color: %1; font-size: 10px; border:none;").arg(Theme::TEXT_MUTED));

        pgrid->addWidget(num_lbl,  0, 0); pgrid->addWidget(num_edit,  0, 1);
        pgrid->addWidget(den_lbl,  0, 2); pgrid->addWidget(den_edit,  0, 3);
        pgrid->addWidget(gain_lbl, 1, 0); pgrid->addWidget(gain_edit, 1, 1);
        pgrid->addWidget(poly_status_lbl, 1, 2, 1, 2);
        pgrid->setColumnStretch(1, 1);
        pgrid->setColumnStretch(3, 1);
        poly_l->addLayout(pgrid);

        // Editable Poles (×) & Zeros (○) Tables Row
        auto* pz_row = new QHBoxLayout();
        poles_card = new PoleZeroEditorCard("G(s) Poles (×)", Theme::ACCENT_POLE, -1.0);
        zeros_card = new PoleZeroEditorCard("G(s) Zeros (○)", Theme::ACCENT_ZERO, -3.0);
        poles_card->peer_card = zeros_card;
        zeros_card->peer_card = poles_card;
        poles_card->syncHeightWithPeer();
        pz_row->addWidget(poles_card, 1);
        pz_row->addWidget(zeros_card, 1);
        poly_l->addLayout(pz_row);

        // Series Compensator Gc(s) Card (Synced with Root Locus & Time Simulator)
        comp_card = new CompensatorConfigCard();
        poly_l->addWidget(comp_card);

        comp_z_card = new UnifiedDiscreteControllerCard();
        comp_z_card->setVisible(false);
        poly_l->addWidget(comp_z_card);

        fb_bar = new FeedbackConfigBar("s", "H");
        poly_l->addWidget(fb_bar);

        tf_math_w = new MathFormulaWidget("", QColor(Theme::ACCENT_ZERO), QColor(Theme::BG_INPUT), 10);
        poly_l->addWidget(tf_math_w);
        left_v->addWidget(poly_card);

        // 2. Frequency Sweep, Loop Mode & Target Gain/Phase Cursor Finder Card
        auto* sys_card = makeCard();
        auto* sl = new QVBoxLayout(sys_card);
        sl->setContentsMargins(10, 6, 10, 6);
        sl->setSpacing(4);
        auto* t1 = new QLabel("2. Frequency-Domain Loop Mode & Sweep Range");
        t1->setStyleSheet(QString("color: %1; font-weight: bold; border:none;").arg(Theme::ACCENT_PID));
        sl->addWidget(t1);

        domain_combo = new QComboBox();
        domain_combo->addItems({
            "Continuous Open-Loop Return Ratio L(jω) = C(jω)G(jω)H(jω)  [GM & PM]",
            "Continuous Closed-Loop System T(jω) = Y(jω)/R(jω)  [Bandwidth & Mr]",
            "Discrete Digital Filter Frequency Response H(e^{jωTs})"
        });
        domain_combo->setMinimumWidth(140);
        domain_combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        domain_combo->setStyleSheet(QString("background-color: %1; color: %2; padding: 3px; font-weight: bold; font-size: 11px;")
                                    .arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY));
        sl->addWidget(domain_combo);

        include_pid_chk = new QCheckBox("Include Tab 2 / Tab 4 PID Controller C(s) / C(z) in Frequency Loop");
        include_pid_chk->setChecked(false);
        include_pid_chk->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 10px; border:none;").arg(Theme::ACCENT_PID));
        sl->addWidget(include_pid_chk);
        include_pid_chk->setVisible(false);

        auto* w_grid = new QGridLayout();
        w_min_edit    = makeDarkEntry("-2", 55);
        w_max_edit    = makeDarkEntry("2", 55);
        cursor_w_edit = makeDarkEntry("1.0", 70);
        auto addW = [&](int c, const QString& lbl, QWidget* w) {
            auto* l = new QLabel(lbl);
            l->setStyleSheet(QString("color: %1; font-size: 9px; font-weight: bold; border:none;").arg(Theme::TEXT_MUTED));
            w_grid->addWidget(l, 0, c);
            w_grid->addWidget(w, 1, c);
        };
        addW(0, "Min log10(ω)", w_min_edit);
        addW(1, "Max log10(ω)", w_max_edit);
        addW(2, "Cursor ω (rad/s)", cursor_w_edit);
        sl->addLayout(w_grid);

        auto* find_row = new QHBoxLayout();
        find_row->setSpacing(5);
        cursor_search_combo = new QComboBox();
        cursor_search_combo->addItems({"Find ω @ Gain (dB):", "Find ω @ Phase (°):"});
        cursor_search_combo->setStyleSheet(QString("background-color: %1; color: %2; padding: 2px 4px; font-weight: bold; font-size: 10px;")
                                           .arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY));
        cursor_search_edit = makeDarkEntry("0.0", 54);
        cursor_search_edit->setToolTip("Enter target Gain (dB) or Phase (deg) and press Enter / Go to move cursor ω (press again to cycle multiple crossings)");
        cursor_search_btn = makeActionBtn("Go ➔", Theme::ACCENT_ZERO);
        cursor_search_btn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        cursor_search_status = new QLabel("");
        cursor_search_status->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 9px; font-weight: bold; border:none;").arg(Theme::TEXT_MUTED));

        find_row->addWidget(cursor_search_combo);
        find_row->addWidget(cursor_search_edit, 1);
        find_row->addWidget(cursor_search_btn);
        find_row->addWidget(cursor_search_status);
        sl->addLayout(find_row);

        left_v->addWidget(sys_card);

        // 3. Stability Margins, Bandwidth, 2nd-Order Transient Bridge & Error Constants Card
        auto* tel_card = makeCard();
        auto* tl = new QVBoxLayout(tel_card);
        tl->setContentsMargins(10, 6, 10, 6);
        tl->setSpacing(4);
        auto* t2 = new QLabel("3. Bode Margins, Bandwidth, 2nd-Order Est. & Error Constants");
        t2->setStyleSheet(QString("color: %1; font-weight: bold; border:none;").arg(Theme::TEXT_PRIMARY));
        tl->addWidget(t2);

        margin_banner = new QFrame();
        margin_banner->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        auto* bl = new QVBoxLayout(margin_banner);
        bl->setContentsMargins(10, 5, 10, 5);
        bl->setSpacing(2);
        auto* btop = new QHBoxLayout();
        banner_title = new QLabel("✔ POSITIVE STABILITY MARGINS");
        banner_right = new QLabel("PM = —° | GM = — dB");
        btop->addWidget(banner_title);
        btop->addStretch();
        btop->addWidget(banner_right);
        banner_sub = new QLabel();
        banner_sub->setWordWrap(true);
        bl->addLayout(btop);
        bl->addWidget(banner_sub);
        tl->addWidget(margin_banner);

        auto* mgrid = new QGridLayout();
        auto makeM = [&](int r, int c, const QString& title, QLabel*& out, QLabel** title_out = nullptr) {
            auto* b = makeCard();
            b->setStyleSheet(QString("background-color: %1; border: 1px solid %2; padding: 4px;").arg(Theme::BG_INPUT, Theme::BORDER_INPUT));
            auto* vl = new QVBoxLayout(b);
            vl->setContentsMargins(6, 3, 6, 3);
            auto* l = new QLabel(title);
            l->setStyleSheet(QString("color: %1; font-size: 9px; font-weight: bold; border:none;").arg(Theme::TEXT_MUTED));
            if (title_out) *title_out = l;
            out = new QLabel("—");
            l->setWordWrap(true); out->setWordWrap(true);
            out->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; font-weight: bold; border:none;").arg(Theme::ACCENT_ZERO));
            vl->addWidget(l);
            vl->addWidget(out);
            mgrid->addWidget(b, r, c);
        };
        makeM(0, 0, "PHASE MARGIN (PM) & ω_gc", m_card1);
        makeM(0, 1, "GAIN MARGIN (GM) & ω_pc", m_card2);
        makeM(1, 0, "CLOSED-LOOP Mr & -3dB BW", m_card3);
        makeM(1, 1, "CURSOR INSPECTION @ ω", m_card4);
        makeM(2, 0, "2ND-ORDER TRANSIENT EST. (BODE)", m_card5, &m_card5_title);
        makeM(2, 1, "SYSTEM TYPE, Kp/Kv/Ka & e_ss", m_card6, &m_card6_title);
        tl->addLayout(mgrid);
        left_v->addWidget(tel_card);

        // 4. Bode Gain K Synthesizer & Paper-Plot 2nd-Order Estimator Card
        bode_tools_card = makeCard();
        auto* dtl = new QVBoxLayout(bode_tools_card);
        dtl->setContentsMargins(10, 6, 10, 6);
        dtl->setSpacing(5);

        auto* t3 = new QLabel("4. Bode Gain K Designer & Plot-Only 2nd-Order Bridge");
        t3->setStyleSheet(QString("color: %1; font-weight: bold; border:none;").arg(Theme::ACCENT_PID));
        dtl->addWidget(t3);

        design_mode_combo = new QComboBox();
        design_mode_combo->addItems({
            "Design Gain K for Target Gain Margin GM (dB)",
            "Design Gain K for Target Phase Margin PM (°)",
            "Design Gain K for Target Overshoot %OS (%)  [2nd-Order Approx]"
        });
        design_mode_combo->setMinimumWidth(140);
        design_mode_combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        design_mode_combo->setStyleSheet(QString("background-color: %1; color: %2; padding: 3px; font-weight: bold; font-size: 10px;")
                                         .arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY));
        dtl->addWidget(design_mode_combo);

        auto* d_row = new QHBoxLayout();
        d_row->setSpacing(5);
        auto* d_lbl = new QLabel("Target:");
        d_lbl->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border:none;").arg(Theme::TEXT_MUTED));
        design_target_edit = makeDarkEntry("10.0", 58);
        auto* solve_k_btn = makeActionBtn("Solve K", Theme::ACCENT_ZERO);
        apply_k_btn = makeActionBtn("Apply K ➔", "#0b0e14", Theme::ACCENT_PID);
        apply_k_btn->setEnabled(false);
        d_row->addWidget(d_lbl);
        d_row->addWidget(design_target_edit, 1);
        d_row->addWidget(solve_k_btn);
        d_row->addWidget(apply_k_btn);
        dtl->addLayout(d_row);

        design_status_lbl = new QLabel("Select a frequency-response target and click Solve K.");
        design_status_lbl->setWordWrap(true);
        design_status_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; border:none;").arg(Theme::TEXT_SECONDARY));
        dtl->addWidget(design_status_lbl);

        design_math_w = new MathFormulaWidget("", QColor(Theme::ACCENT_ZERO), QColor(Theme::BG_INPUT), 9);
        design_math_w->setVisible(false);
        dtl->addWidget(design_math_w);

        // Separator + Paper-Plot 2nd-Order Estimator (for printed Bode plots without G(s), e.g., P10.25)
        auto* sep = new QFrame();
        sep->setFrameShape(QFrame::HLine);
        sep->setStyleSheet(QString("color: %1; background-color: %1; max-height: 1px; border:none;").arg(Theme::BORDER_PANEL));
        dtl->addWidget(sep);

        auto* p_hdr = new QHBoxLayout();
        auto* p_title = new QLabel("From Bode Plot Values (PM & ω_BW / ω_gc ➔ ζ, %OS, Ts, Tp):");
        p_title->setWordWrap(true);
        p_title->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border:none;").arg(Theme::ACCENT_LOCUS));
        auto* copy_live_btn = makeActionBtn("Use Live", Theme::TEXT_SECONDARY, Theme::BG_INPUT);
        copy_live_btn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        auto* open_id_btn = makeActionBtn("📈 Plot ID...", Theme::ACCENT_PID, Theme::BG_INPUT);
        open_id_btn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        open_id_btn->setToolTip("Open Experimental Step & Open-Loop Bode Plot Identifier");
        p_hdr->addWidget(p_title, 1);
        p_hdr->addWidget(copy_live_btn);
        p_hdr->addWidget(open_id_btn);
        dtl->addLayout(p_hdr);

        auto* p_row = new QHBoxLayout();
        p_row->setSpacing(5);
        auto* pm_l = new QLabel("PM (°):");
        pm_l->setStyleSheet(QString("color: %1; font-size: 10px; border:none;").arg(Theme::TEXT_MUTED));
        plot_pm_edit = makeDarkEntry("50.0", 48);
        plot_w_mode_combo = new QComboBox();
        plot_w_mode_combo->addItems({"ω_BW (-3dB):", "ω_gc (0dB):"});
        plot_w_mode_combo->setStyleSheet(QString("background-color: %1; color: %2; padding: 2px 4px; font-weight: bold; font-size: 10px;")
                                         .arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY));
        plot_bw_edit = makeDarkEntry("4.0", 48);
        p_row->addWidget(pm_l);
        p_row->addWidget(plot_pm_edit, 1);
        p_row->addWidget(plot_w_mode_combo);
        p_row->addWidget(plot_bw_edit, 1);
        dtl->addLayout(p_row);

        plot_est_lbl = new QLabel("—");
        plot_est_lbl->setWordWrap(true);
        plot_est_lbl->setStyleSheet(QString("background-color: %1; color: %2; font-family: Monospace; font-size: 10px; font-weight: bold; padding: 4px 6px; border-radius: 4px; border: 1px solid %3;")
                                    .arg(Theme::BG_INPUT, Theme::ACCENT_ZERO, Theme::BORDER_INPUT));
        dtl->addWidget(plot_est_lbl);
        left_v->addWidget(bode_tools_card);

        left_v->addStretch(1);

        // Right Plot Panel (Bode / Nyquist Switcher + Asymptotes, Mirror, Margin, Ghost & Link ω Toggles)
        auto* right_card = makeCard();
        auto* rl = new QVBoxLayout(right_card);

        auto* plot_top_row = new QHBoxLayout();
        plot_top_row->setContentsMargins(0, 0, 0, 0);
        auto* pt = new QLabel("Frequency-Domain Bode & Nyquist");
        pt->setToolTip("Left-Click/Drag: Sweep ω Cursor • Middle-Drag or Ctrl+Left-Drag: Pan Mag or Phase independently • Scroll: Zoom (Shift+Scroll: Y-only, Ctrl+Scroll: ω-only) • Double-Click: Reset Pane");
        pt->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 13px; border:none;").arg(Theme::TEXT_PRIMARY));
        auto* fit_b = makeActionBtn("Fit View", Theme::TEXT_PRIMARY, Theme::BG_PANEL);
        fit_b->setToolTip("Reset Magnitude, Phase, and Nyquist viewports to default bounds");
        fit_b->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        plot_top_row->addWidget(pt);
        plot_top_row->addStretch();
        plot_top_row->addWidget(fit_b);
        rl->addLayout(plot_top_row);

        auto* rb_bode = new QRadioButton("Bode Plot"); rb_bode->setChecked(true);
        auto* rb_nyq  = new QRadioButton("Nyquist Polar");
        for (auto* rb : {rb_bode, rb_nyq}) {
            rb->setStyleSheet(QString("QRadioButton { color: %1; font-weight: bold; font-size: 11px; border:none; }").arg(Theme::TEXT_PRIMARY));
        }

        chk_asymp  = new QCheckBox("Asymptotes");       chk_asymp->setChecked(true);
        chk_mirror = new QCheckBox("ω < 0 Mirror");     chk_mirror->setChecked(true); chk_mirror->setVisible(false);
        chk_marg   = new QCheckBox("GM/PM & BW");       chk_marg->setChecked(true);
        chk_ghost  = new QCheckBox("👻 Ghost Uncomp."); chk_ghost->setChecked(true);
        chk_link_w = new QCheckBox("🔗 Link ω");        chk_link_w->setChecked(true);
        chk_link_w->setToolTip("Keep horizontal frequency axis (ω) aligned between Magnitude and Phase while panning/zooming vertical ranges independently");

        chk_asymp->setStyleSheet(QString("QCheckBox { color: %1; font-weight: bold; font-size: 11px; border:none; }").arg(Theme::ACCENT_OPEN));
        chk_mirror->setStyleSheet(QString("QCheckBox { color: %1; font-weight: bold; font-size: 11px; border:none; }").arg(Theme::ACCENT_ASYMP));
        chk_marg->setStyleSheet(QString("QCheckBox { color: %1; font-weight: bold; font-size: 11px; border:none; }").arg(Theme::ACCENT_PID));
        chk_ghost->setStyleSheet(QString("QCheckBox { color: %1; font-weight: bold; font-size: 11px; border:none; }").arg(Theme::TEXT_SECONDARY));
        chk_link_w->setStyleSheet(QString("QCheckBox { color: %1; font-weight: bold; font-size: 11px; border:none; }").arg(Theme::ACCENT_ZERO));

        auto* chk_flow = new FlowLayout(nullptr, 0, 10, 4);
        chk_flow->addWidget(rb_bode);
        chk_flow->addWidget(rb_nyq);
        chk_flow->addWidget(chk_asymp);
        chk_flow->addWidget(chk_mirror);
        chk_flow->addWidget(chk_marg);
        chk_flow->addWidget(chk_ghost);
        chk_flow->addWidget(chk_link_w);
        rl->addLayout(chk_flow);

        canvas = new BodeNyquistCanvas();
        attachSvgExportMenu(canvas, "ezpz_bode_nyquist.svg");
        attachCanvasZoomShortcuts(this, canvas);
        rl->addWidget(canvas, 1);

        configureMainSplitter(splitter, wrapInLeftScroll(left_w, 375), right_card);

        // Connections
        connect(solve_btn, &QPushButton::clicked, this, &FrequencyResponseTab::applyPolyNumDen);
        connect(num_edit, &QLineEdit::returnPressed, this, &FrequencyResponseTab::applyPolyNumDen);
        connect(den_edit, &QLineEdit::returnPressed, this, &FrequencyResponseTab::applyPolyNumDen);

        auto applyGainEdit = [this]() {
            if (updating_ui) return;
            double k = parseNumericInput(gain_edit->text().toStdString(), 1.0);
            if (domain_combo->currentIndex() != 2) {
                loop_k_s_ = k;
                model->plant_gain = loop_k_s_ * num_scale_s_;
            } else {
                loop_k_z_ = k;
                model->filter_gain = loop_k_z_ * num_scale_z_;
            }
            evaluateCurrent(true);
        };
        connect(gain_edit, &QLineEdit::editingFinished, this, applyGainEdit);
        connect(gain_edit, &QLineEdit::returnPressed,   this, applyGainEdit);

        comp_card->onChanged = [this]() {
            if (updating_ui) return;
            comp_card->syncToModelS(model);
            model->syncCompensatorToPidGains();
            syncPidCheckboxState();
            evaluateCurrent(true);
        };

        comp_z_card->onChanged = [this]() {
            if (updating_ui) return;
            comp_z_card->syncToModelZ(model);
            evaluateCurrent(true);
        };

        fb_bar->onChanged = [this]() {
            if (updating_ui) return;
            if (domain_combo->currentIndex() != 2) fb_bar->syncToModelS(model);
            else fb_bar->syncToModelZ(model);
            evaluateCurrent(true);
        };

        poles_card->onValuesChanged = [this]() {
            if (updating_ui) return;
            updating_ui = true;
            if (domain_combo->currentIndex() != 2) {
                model->poles = poles_card->getValues();
                den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->poles, "s")));
            } else {
                model->z_poles = poles_card->getValues();
                den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->z_poles, "z")));
            }
            updating_ui = false;
            evaluateCurrent(true);
        };

        zeros_card->onValuesChanged = [this]() {
            if (updating_ui) return;
            updating_ui = true;
            if (domain_combo->currentIndex() != 2) {
                model->zeros = zeros_card->getValues();
                num_edit->setText(QString::fromStdString(formatScaledNum(model->zeros, num_scale_s_, "s")));
            } else {
                model->z_zeros = zeros_card->getValues();
                num_edit->setText(QString::fromStdString(formatScaledNum(model->z_zeros, num_scale_z_, "z")));
            }
            updating_ui = false;
            evaluateCurrent(true);
        };

        connect(domain_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
            if (updating_ui) return;
            cursor_search_matches_.clear();
            canvas->resetView();
            loadFromModel();
        });
        connect(include_pid_chk, &QCheckBox::toggled, this, [this](bool) {
            cursor_search_matches_.clear();
            evaluateCurrent(false);
        });

        auto applySweepBounds = [this]() {
            if (updating_ui) return;
            base_wmin_exp_ = parseNumericInput(w_min_edit->text().toStdString(), -2.0);
            base_wmax_exp_ = parseNumericInput(w_max_edit->text().toStdString(),  2.0);
            if (base_wmax_exp_ <= base_wmin_exp_) base_wmax_exp_ = base_wmin_exp_ + 2.0;
            canvas->notifySweepRangeEdited();
            evaluateCurrent(false);
        };
        connect(w_min_edit, &QLineEdit::editingFinished, this, applySweepBounds);
        connect(w_min_edit, &QLineEdit::returnPressed,   this, applySweepBounds);
        connect(w_max_edit, &QLineEdit::editingFinished, this, applySweepBounds);
        connect(w_max_edit, &QLineEdit::returnPressed,   this, applySweepBounds);

        connect(cursor_w_edit, &QLineEdit::editingFinished, this, [this]() { evaluateCurrent(false); });
        connect(cursor_w_edit, &QLineEdit::returnPressed,   this, [this]() { evaluateCurrent(false); });

        // Target Gain / Phase Cursor Finder Connections
        connect(cursor_search_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
            cursor_search_matches_.clear();
            cursor_search_idx_ = -1;
            cursor_search_btn->setText("Go ➔");
            cursor_search_status->setText("");
            cursor_search_edit->setText(idx == 0 ? "0.0" : "-135.0");
        });
        connect(cursor_search_btn,  &QPushButton::clicked,     this, &FrequencyResponseTab::jumpCursorToTargetValue);
        connect(cursor_search_edit, &QLineEdit::returnPressed, this, &FrequencyResponseTab::jumpCursorToTargetValue);

        // Card 4 Connections: Bode Gain K Synthesizer & Paper-Plot Estimator
        connect(design_mode_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
            if (idx == 0) design_target_edit->setText("10.0");
            else if (idx == 1) design_target_edit->setText("50.0");
            else design_target_edit->setText("15.0");
            runBodeGainDesigner();
        });
        connect(solve_k_btn, &QPushButton::clicked, this, &FrequencyResponseTab::runBodeGainDesigner);
        connect(design_target_edit, &QLineEdit::returnPressed, this, &FrequencyResponseTab::runBodeGainDesigner);
        connect(apply_k_btn, &QPushButton::clicked, this, [this]() {
            if (!last_k_design.ok || domain_combo->currentIndex() == 2) return;
            double eff_scale = (std::abs(num_scale_s_) > 1e-14) ? num_scale_s_ : 1.0;
            loop_k_s_ = last_k_design.solved_k / eff_scale;
            model->plant_gain = last_k_design.solved_k;
            updating_ui = true;
            gain_edit->setText(QString::fromStdString(PRECISION.fmt(loop_k_s_)));
            cursor_w_edit->setText(QString::number(last_k_design.design_w, 'g', 5));
            updating_ui = false;
            evaluateCurrent(true);
        });

        connect(plot_pm_edit, &QLineEdit::textChanged, this, &FrequencyResponseTab::updatePlotOnlyEstimator);
        connect(plot_bw_edit, &QLineEdit::textChanged, this, &FrequencyResponseTab::updatePlotOnlyEstimator);
        connect(plot_w_mode_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
            updatePlotOnlyEstimator();
        });
        connect(copy_live_btn, &QPushButton::clicked, this, [this]() {
            if (!canvas->freq_res.has_value()) return;
            const auto& r = canvas->freq_res.value();
            if (r.pm_deg.has_value()) plot_pm_edit->setText(QString::fromStdString(PRECISION.fmt(r.pm_deg.value())));
            bool want_wgc = (plot_w_mode_combo && plot_w_mode_combo->currentIndex() == 1);
            if (want_wgc && r.w_gc.has_value()) plot_bw_edit->setText(QString::fromStdString(PRECISION.fmt(r.w_gc.value())));
            else if (r.w_bw.has_value()) plot_bw_edit->setText(QString::fromStdString(PRECISION.fmt(r.w_bw.value())));
            else if (r.w_ol_bw_approx.has_value()) plot_bw_edit->setText(QString::fromStdString(PRECISION.fmt(r.w_ol_bw_approx.value())));
            updatePlotOnlyEstimator();
        });
        connect(open_id_btn, &QPushButton::clicked, this, [this]() {
            bode_dlg_inputs_["kp"] = model->kp;
            bode_dlg_inputs_["kd"] = model->kd;
            bode_dlg_inputs_["ki"] = model->ki;
            auto* dlg = new DesignParametersDialog(
                model, &bode_dlg_locks_, &bode_dlg_inputs_,
                [this](const ConstraintMatrixAnalysis& ans) {
                    model->pid_enabled = true;
                    model->kp = ans.solved.at("kp");
                    model->ki = ans.solved.at("ki");
                    model->kd = ans.solved.at("kd");
                    loadFromModel();
                    evaluateCurrent(true);
                },
                nullptr, this, nullptr, nullptr,
                [this]() {
                    loadFromModel();
                    evaluateCurrent(true);
                }
            );
            dlg->setAttribute(Qt::WA_DeleteOnClose);
            dlg->switchSubPage(3); // Open directly on "4. 📈 Identify from Plot"
            dlg->show();
        });

        connect(rb_bode, &QRadioButton::toggled, this, [this](bool is_bode) {
            canvas->nyquist_mode = !is_bode;
            bool is_z = (domain_combo->currentIndex() == 2);
            chk_asymp->setVisible(is_bode && !is_z);
            chk_link_w->setVisible(is_bode);
            chk_mirror->setVisible(!is_bode);
            canvas->update();
        });
        connect(chk_asymp,  &QCheckBox::toggled, this, [this](bool v) { canvas->show_asymptotes = v; canvas->update(); });
        connect(chk_mirror, &QCheckBox::toggled, this, [this](bool v) { canvas->show_mirror_nyquist = v; canvas->update(); });
        connect(chk_marg,   &QCheckBox::toggled, this, [this](bool v) { canvas->show_margins = v; canvas->update(); });
        connect(chk_ghost,  &QCheckBox::toggled, this, [this](bool v) { canvas->show_ghost = v; canvas->update(); });
        connect(chk_link_w, &QCheckBox::toggled, this, [this](bool v) {
            canvas->link_bode_w = v;
            canvas->syncLinkedFrequency();
        });
        connect(fit_b,      &QPushButton::clicked, this, [this]() { canvas->resetView(); });

        canvas->onFrequencySelected = [this](double w_sel) {
            cursor_w_edit->setText(QString::number(w_sel, 'g', 5));
            evaluateCurrent(false);
        };

        // Dynamically expand Min/Max log10(ω) & resample as the user pans or zooms so the plot never abruptly stops!
        canvas->onViewportFrequencyRangeChanged = [this](double req_lmin, double req_lmax) {
            if (updating_ui || domain_combo->currentIndex() == 2) return;
            double cur_lo = parseNumericInput(w_min_edit->text().toStdString(), -2.0);
            double cur_hi = parseNumericInput(w_max_edit->text().toStdString(),  2.0);
            double new_lo = std::min(cur_lo, std::floor(req_lmin * 4.0) / 4.0);
            double new_hi = std::max(cur_hi, std::ceil(req_lmax  * 4.0) / 4.0);
            if (new_lo < cur_lo - 1e-4 || new_hi > cur_hi + 1e-4) {
                updating_ui = true;
                w_min_edit->setText(QString::number(new_lo, 'g', 4));
                w_max_edit->setText(QString::number(new_hi, 'g', 4));
                updating_ui = false;
                evaluateCurrent(false);
            }
        };

        // Restore user's baseline Min/Max log10(ω) window when Fit View is pressed
        canvas->onResetViewRequested = [this]() {
            if (updating_ui || domain_combo->currentIndex() == 2) return;
            double cur_lo = parseNumericInput(w_min_edit->text().toStdString(), -2.0);
            double cur_hi = parseNumericInput(w_max_edit->text().toStdString(),  2.0);
            if (std::abs(cur_lo - base_wmin_exp_) > 1e-4 || std::abs(cur_hi - base_wmax_exp_) > 1e-4) {
                updating_ui = true;
                w_min_edit->setText(QString::number(base_wmin_exp_, 'g', 4));
                w_max_edit->setText(QString::number(base_wmax_exp_, 'g', 4));
                updating_ui = false;
                evaluateCurrent(false);
            }
        };

        updatePlotOnlyEstimator();
        loadFromModel();
    }

    void jumpCursorToTargetValue() {
        if (!cursor_search_combo || !cursor_search_edit) return;
        int s_mode = cursor_search_combo->currentIndex(); // 0 = Gain (dB), 1 = Phase (deg)
        QString raw_txt = cursor_search_edit->text().trimmed();
        double target = parseNumericInput(raw_txt.toStdString(), 0.0);

        // Pressing Enter / Go repeatedly with the same target cycles through all matching crossings!
        if (!cursor_search_matches_.empty() && s_mode == last_search_mode_ && raw_txt == last_search_text_) {
            cursor_search_idx_ = (cursor_search_idx_ + 1) % static_cast<int>(cursor_search_matches_.size());
        } else {
            double wmin_e = parseNumericInput(w_min_edit->text().toStdString(), -2.0);
            double wmax_e = parseNumericInput(w_max_edit->text().toStdString(),  2.0);
            if (wmax_e <= wmin_e) wmax_e = wmin_e + 2.0;

            cursor_search_matches_ = FrequencyDomainEngine::findFrequenciesAtTarget(
                model, domain_combo->currentIndex(), include_pid_chk->isChecked(),
                (s_mode == 1), target, wmin_e, wmax_e);
            last_search_mode_ = s_mode;
            last_search_text_ = raw_txt;
            cursor_search_idx_ = cursor_search_matches_.empty() ? -1 : 0;
        }

        if (cursor_search_matches_.empty()) {
            cursor_search_btn->setText("Go ➔");
            cursor_search_status->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 9px; font-weight: bold; border:none;").arg(Theme::ACCENT_OPEN));
            cursor_search_status->setText("No match");
            return;
        }

        double w_hit = cursor_search_matches_[cursor_search_idx_];
        int n_hits = static_cast<int>(cursor_search_matches_.size());

        // Auto-expand Min/Max log10(ω) in continuous modes if the crossing fell outside the sampled sweep
        if (domain_combo->currentIndex() != 2) {
            double lw = std::log10(w_hit);
            double wmin_e = parseNumericInput(w_min_edit->text().toStdString(), -2.0);
            double wmax_e = parseNumericInput(w_max_edit->text().toStdString(),  2.0);
            if (lw < wmin_e || lw > wmax_e) {
                updating_ui = true;
                if (lw < wmin_e) w_min_edit->setText(QString::number(std::floor(lw) - 1.0, 'g', 4));
                if (lw > wmax_e) w_max_edit->setText(QString::number(std::ceil(lw)  + 1.0, 'g', 4));
                updating_ui = false;
            }
        }

        cursor_w_edit->setText(QString::number(w_hit, 'g', 6));
        evaluateCurrent(false);
        canvas->ensureFrequencyVisible(w_hit);

        cursor_search_status->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 9px; font-weight: bold; border:none;").arg(Theme::ACCENT_PID));
        if (n_hits > 1) {
            cursor_search_btn->setText("Next ➔");
            cursor_search_status->setText(QString("%1/%2").arg(cursor_search_idx_ + 1).arg(n_hits));
        } else {
            cursor_search_btn->setText("Go ➔");
            cursor_search_status->setText("✔");
        }
    }

    void runBodeGainDesigner() {
        if (!design_mode_combo || !design_target_edit || domain_combo->currentIndex() == 2) return;
        int t_mode = design_mode_combo->currentIndex();
        double t_val = parseNumericInput(design_target_edit->text().toStdString(), 10.0);
        last_k_design = FrequencyDomainEngine::designGainK(model, include_pid_chk->isChecked(), t_mode, t_val);

        apply_k_btn->setEnabled(last_k_design.ok);
        if (last_k_design.ok) {
            QString col = last_k_design.cl_stable ? Theme::ACCENT_PID : Theme::ACCENT_OPEN;
            design_status_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; font-size: 10px; border:none;").arg(col));
            design_status_lbl->setText(QString::fromStdString("✔ " + last_k_design.summary));
            design_math_w->setLatex(QString::fromStdString(last_k_design.latex_steps));
            design_math_w->setVisible(true);
        } else {
            design_status_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; border:none;").arg(Theme::ACCENT_OPEN));
            design_status_lbl->setText(QString::fromStdString("⚠ " + last_k_design.summary));
            design_math_w->setVisible(false);
        }
    }

    void updatePlotOnlyEstimator() {
        if (!plot_pm_edit || !plot_bw_edit || !plot_est_lbl) return;
        double pm = parseNumericInput(plot_pm_edit->text().toStdString(), 0.0);
        double wv = parseNumericInput(plot_bw_edit->text().toStdString(), 0.0);
        bool use_wgc = (plot_w_mode_combo && plot_w_mode_combo->currentIndex() == 1);
        QString w_tag = use_wgc ? "ω_gc" : "ω_BW";
        if (pm <= 0.0 || pm >= 90.0) {
            plot_est_lbl->setText(QString("Enter 0° < PM < 90° (and %1 > 0) from Bode plot").arg(w_tag));
            return;
        }
        double z  = niseZetaFromPm(pm);
        double os = niseOsFromZeta(z);
        if (wv <= 1e-12) {
            plot_est_lbl->setText(QString("ζ ≈ %1   |   %OS ≈ %2%\n(Enter %3 > 0 for ωn, Ts, Tp)")
                .arg(QString::fromStdString(PRECISION.fmt(z)))
                .arg(QString::fromStdString(PRECISION.fmt(os)))
                .arg(w_tag));
            return;
        }
        double wn = use_wgc ? niseWnFromWgcZeta(wv, z) : niseWnFromBwZeta(wv, z);
        double ts = use_wgc ? niseTsFromWgcZeta(wv, z) : niseTsFromBwZeta(wv, z);
        double tp = use_wgc ? niseTpFromWgcZeta(wv, z) : niseTpFromBwZeta(wv, z);
        QString tp_s = (z < 1.0)
            ? (QString::fromStdString(PRECISION.fmt(tp)) + " s")
            : "N/A (ζ≥1)";
        plot_est_lbl->setText(QString("ζ ≈ %1   |   %OS ≈ %2%   |   ωn ≈ %3 r/s\nTs (±2%) ≈ %4 s   |   Tp ≈ %5")
            .arg(QString::fromStdString(PRECISION.fmt(z)))
            .arg(QString::fromStdString(PRECISION.fmt(os)))
            .arg(QString::fromStdString(PRECISION.fmt(wn)))
            .arg(QString::fromStdString(PRECISION.fmt(ts)))
            .arg(tp_s));
    }

    void syncPidCheckboxState() {
        if (include_pid_chk) include_pid_chk->setVisible(false);
    }

    static std::string formatScaledNum(const std::vector<Complex>& roots, double k_scalar, const std::string& var) {
        if (std::abs(k_scalar) < 1e-14) return "0";
        return formatPolynomialFromRoots(roots, var, k_scalar);
    }

    void applyPolyNumDen() {
        try {
            auto pn = parsePolynomialInput(num_edit->text().toStdString());
            auto pd = parsePolynomialInput(den_edit->text().toStdString());
            if (std::abs(pd.leading_gain) <= 1e-14)
                throw std::runtime_error("Divide by zero: Den cannot be 0.");
            if (std::abs(pn.leading_gain) <= 1e-14)
                throw std::runtime_error("Zero numerator: Num cannot be 0.");

            double poly_ratio = pn.leading_gain / pd.leading_gain;
            double k_box = parseNumericInput(gain_edit->text().toStdString(), 1.0);

            if (domain_combo->currentIndex() != 2) {
                model->zeros = pn.roots;
                model->poles = pd.roots;
                num_scale_s_ = poly_ratio;
                loop_k_s_    = k_box;
                model->plant_gain = loop_k_s_ * num_scale_s_;

                updating_ui = true;
                poles_card->setValues(model->poles);
                zeros_card->setValues(model->zeros);
                num_edit->setText(QString::fromStdString(formatScaledNum(model->zeros, num_scale_s_, "s")));
                den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->poles, "s")));
                gain_edit->setText(QString::fromStdString(PRECISION.fmt(loop_k_s_)));
                updating_ui = false;

                if (comp_card) comp_card->syncToModelS(model);
                if (fb_bar) fb_bar->syncToModelS(model);

                poly_status_lbl->setText(QString("✔ Solved %1 s-Poles & %2 s-Zeros (Total Gain = %3)")
                                         .arg(model->poles.size()).arg(model->zeros.size())
                                         .arg(QString::fromStdString(PRECISION.fmt(model->plant_gain))));
            } else {
                model->z_zeros = pn.roots;
                model->z_poles = pd.roots;
                num_scale_z_ = poly_ratio;
                loop_k_z_    = k_box;
                model->filter_gain = loop_k_z_ * num_scale_z_;

                updating_ui = true;
                poles_card->setValues(model->z_poles);
                zeros_card->setValues(model->z_zeros);
                num_edit->setText(QString::fromStdString(formatScaledNum(model->z_zeros, num_scale_z_, "z")));
                den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->z_poles, "z")));
                gain_edit->setText(QString::fromStdString(PRECISION.fmt(loop_k_z_)));
                updating_ui = false;

                if (comp_z_card) comp_z_card->syncToModelZ(model);
                if (fb_bar) fb_bar->syncToModelZ(model);

                poly_status_lbl->setText(QString("✔ Solved %1 z-Poles & %2 z-Zeros (Total Kd = %3)")
                                         .arg(model->z_poles.size()).arg(model->z_zeros.size())
                                         .arg(QString::fromStdString(PRECISION.fmt(model->filter_gain))));
            }
            evaluateCurrent(true);
        } catch (const std::exception& e) {
            poly_status_lbl->setText(QString("⚠ Polynomial error: %1").arg(e.what()));
        }
    }

    void loadFromModel() {
        updating_ui = true;
        cursor_search_matches_.clear();
        bool is_z = (domain_combo->currentIndex() == 2);
        w_min_edit->setEnabled(!is_z);
        w_max_edit->setEnabled(!is_z);
        if (chk_asymp) chk_asymp->setVisible(!canvas->nyquist_mode && !is_z);
        if (chk_link_w) chk_link_w->setVisible(!canvas->nyquist_mode);
        if (bode_tools_card) bode_tools_card->setVisible(!is_z);

        if (!is_z) {
            if (std::abs(loop_k_s_ * num_scale_s_ - model->plant_gain) > 1e-9) {
                num_scale_s_ = model->plant_gain;
                loop_k_s_    = 1.0;
            }
            poles_card->setValues(model->poles);
            zeros_card->setValues(model->zeros);
            num_edit->setText(QString::fromStdString(formatScaledNum(model->zeros, num_scale_s_, "s")));
            den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->poles, "s")));
            gain_edit->setText(QString::fromStdString(PRECISION.fmt(loop_k_s_)));
            poly_title_lbl->setText("1. Plant Transfer Function  G(s) = K · Num(s) / Den(s)");
            num_lbl->setText("Num(s):");
            den_lbl->setText("Den(s):");
            gain_lbl->setText("Gain K:");

            if (comp_card) {
                comp_card->setVisible(true);
                comp_card->loadFromModelS(model);
            }
            if (comp_z_card) comp_z_card->setVisible(false);
            fb_bar->domain_var = "s";
            fb_bar->unity_rb->setText("Unity (H = 1)");
            fb_bar->custom_rb->setText("Custom H(s)");
            fb_bar->view_mode_btn->setText(fb_bar->show_closed_loop_ts ? "Formula: Closed-Loop T(s)" : "Formula: G(s), H(s)");
            fb_bar->loadFromModelS(model);
        } else {
            poly_title_lbl->setText("1. Digital Filter  H(z) = Kd · Num(z) / Den(z)");
            num_lbl->setText("Num(z):");
            den_lbl->setText("Den(z):");
            gain_lbl->setText("Gain Kd:");
            if (std::abs(loop_k_z_ * num_scale_z_ - model->filter_gain) > 1e-9) {
                num_scale_z_ = model->filter_gain;
                loop_k_z_    = 1.0;
            }
            poles_card->setValues(model->z_poles);
            zeros_card->setValues(model->z_zeros);
            num_edit->setText(QString::fromStdString(formatScaledNum(model->z_zeros, num_scale_z_, "z")));
            den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->z_poles, "z")));
            gain_edit->setText(QString::fromStdString(PRECISION.fmt(loop_k_z_)));

            if (comp_card) comp_card->setVisible(false);
            if (comp_z_card) {
                comp_z_card->setVisible(true);
                comp_z_card->loadFromModelZ(model);
            }
            fb_bar->domain_var = "z";
            fb_bar->unity_rb->setText("Unity (H_fb = 1)");
            fb_bar->custom_rb->setText("Custom H_fb(z)");
            fb_bar->view_mode_btn->setText(fb_bar->show_closed_loop_ts ? "Formula: Closed-Loop T(z)" : "Formula: H(z), H_fb(z)");
            fb_bar->loadFromModelZ(model);
        }
        syncPidCheckboxState();
        updating_ui = false;
        evaluateCurrent(false);
    }

    void evaluateCurrent(bool notify = false) {
        if (updating_ui) return;
        if (notify) {
            cursor_search_matches_.clear();
            if (cursor_search_btn) cursor_search_btn->setText("Go ➔");
            if (cursor_search_status) cursor_search_status->setText("");
        }

        int m_idx = domain_combo->currentIndex();
        bool pid_on = include_pid_chk->isChecked();
        double wmin_e = parseNumericInput(w_min_edit->text().toStdString(), -2.0);
        double wmax_e = parseNumericInput(w_max_edit->text().toStdString(),  2.0);
        if (wmax_e <= wmin_e) wmax_e = wmin_e + 2.0;
        double cw = std::max(1e-8, parseNumericInput(cursor_w_edit->text().toStdString(), 1.0));

        if (m_idx != 2) {
            tf_math_w->setLatex(QString::fromStdString(fb_bar->formatActiveLatexS(model, true)));
        } else {
            tf_math_w->setLatex(QString::fromStdString(fb_bar->formatActiveLatexZ(model, true)));
        }

        auto res = FrequencyDomainEngine::evaluate(model, m_idx, pid_on, wmin_e, wmax_e, cw);
        canvas->freq_res = res;

        auto fmtValInf = [](double v) -> QString {
            if (!std::isfinite(v)) return (v < 0.0) ? "-∞" : "∞";
            return QString::fromStdString(PRECISION.fmt(v));
        };
        auto fmtOptInf = [&](const std::optional<double>& ov, const char* none_s = "N/A") -> QString {
            if (!ov.has_value()) return QString::fromUtf8(none_s);
            return fmtValInf(ov.value());
        };

        QString bg = Theme::BANNER_OK_BG, bd = Theme::BANNER_OK_BD, fg = Theme::BANNER_OK_FG;

        if (m_idx != 2) {
            if (m_card5_title) m_card5_title->setText("2ND-ORDER TRANSIENT EST. (BODE)");
            if (m_card6_title) m_card6_title->setText("SYSTEM TYPE, Kp/Kv/Ka & e_ss");

            bool pm_ok = !res.pm_deg.has_value() || (res.pm_deg.value() > 0.0);
            bool gm_ok = !res.gm_db.has_value()  || (res.gm_db.value() > 0.0);

            if (!res.cl_stable) {
                bg = Theme::BANNER_ERR_BG; bd = Theme::BANNER_ERR_BD; fg = Theme::BANNER_ERR_FG;
                banner_title->setText(QString("✖ CLOSED-LOOP UNSTABLE (%1 RHP Pole%2)")
                                      .arg(res.cl_rhp_poles).arg(res.cl_rhp_poles == 1 ? "" : "s"));
            } else if (res.ol_rhp_poles > 0) {
                bg = Theme::BANNER_WARN_BG; bd = Theme::BANNER_WARN_BD; fg = Theme::BANNER_WARN_FG;
                banner_title->setText(QString("✔ CL STABLE VIA FEEDBACK (Open-Loop P = %1 RHP Pole%2)")
                                      .arg(res.ol_rhp_poles).arg(res.ol_rhp_poles == 1 ? "" : "s"));
            } else if (!pm_ok || !gm_ok) {
                bg = Theme::BANNER_WARN_BG; bd = Theme::BANNER_WARN_BD; fg = Theme::BANNER_WARN_FG;
                banner_title->setText("⚠ CRITICAL / MARGINAL STABILITY MARGINS");
            } else {
                banner_title->setText(m_idx == 0 ? "✔ CLOSED-LOOP STABLE & POSITIVE MARGINS"
                                                 : "✔ CLOSED-LOOP T(jω) STABLE");
            }

            if (m_idx == 0) {
                banner_right->setText(QString("PM = %1° | GM = %2 dB")
                    .arg(QString::fromStdString(PRECISION.fmt(res.pm_deg, false, false, "∞")))
                    .arg(QString::fromStdString(PRECISION.fmt(res.gm_db, false, false, "∞"))));
            } else {
                banner_right->setText(QString("Mr = %1 dB | BW = %2 r/s")
                    .arg(QString::fromStdString(PRECISION.fmt(res.mr_db)))
                    .arg(QString::fromStdString(PRECISION.fmt(res.w_bw, false, false, "N/A"))));
            }

            std::string corners_s;
            for (size_t i = 0; i < std::min<size_t>(4, res.corner_labels.size()); ++i) {
                corners_s += (i ? ", " : "") + res.corner_labels[i];
            }
            if (res.corner_labels.size() > 4) corners_s += ", …";

            std::string dc_str;
            if (res.dc_gain_db.has_value()) {
                dc_str = PRECISION.fmt(res.dc_gain_db.value()) + " dB";
            } else if (res.n_pole_orig > 0) {
                dc_str = "+∞ dB (Type " + std::to_string(res.n_pole_orig) + ")";
            } else {
                dc_str = "-∞ dB (Zero @ s=0)";
            }

            QString ghost_note;
            if (res.has_ghost && (res.ghost_pm_deg.has_value() || res.ghost_gm_db.has_value())) {
                ghost_note = QString("   •   Uncomp: PM=%1°, GM=%2 dB")
                    .arg(QString::fromStdString(PRECISION.fmt(res.ghost_pm_deg, false, false, "∞")))
                    .arg(QString::fromStdString(PRECISION.fmt(res.ghost_gm_db, false, false, "∞")));
            }

            banner_sub->setText(QString("Corners ωc: [%1]   •   DC Gain: %2%3")
                .arg(QString::fromStdString(corners_s.empty() ? "None" : corners_s))
                .arg(QString::fromStdString(dc_str))
                .arg(ghost_note));

            // Card 1: Phase Margin + any secondary 0 dB crossing (e.g. P10.44)
            QString gc_multi = (res.num_gc_crossings > 1) ? QString(" (%1×)").arg(res.num_gc_crossings) : "";
            QString gc_extra;
            if (res.gc_crossings.size() > 1 && res.w_gc.has_value()) {
                for (const auto& cx : res.gc_crossings) {
                    if (std::abs(std::log10(cx.w) - std::log10(res.w_gc.value())) > 1e-3) {
                        gc_extra = QString("\nOther 0dB: %1° @ %2")
                            .arg(QString::fromStdString(PRECISION.fmt(cx.margin)))
                            .arg(QString::fromStdString(PRECISION.fmt(cx.w)));
                        break;
                    }
                }
            }
            m_card1->setText(QString("PM: %1°%2\n@ ω_gc = %3 rad/s%4")
                .arg(QString::fromStdString(PRECISION.fmt(res.pm_deg, false, false, "∞")))
                .arg(gc_multi)
                .arg(QString::fromStdString(PRECISION.fmt(res.w_gc, false, false, "None")))
                .arg(gc_extra));

            // Card 2: Gain Margin + any secondary -180° crossing
            QString pc_multi = (res.num_pc_crossings > 1) ? QString(" (%1×)").arg(res.num_pc_crossings) : "";
            QString pc_extra;
            if (res.pc_crossings.size() > 1 && res.w_pc.has_value()) {
                for (const auto& cx : res.pc_crossings) {
                    if (std::abs(std::log10(cx.w) - std::log10(res.w_pc.value())) > 1e-3) {
                        pc_extra = QString("\nOther 180°: %1 dB @ %2")
                            .arg(QString::fromStdString(PRECISION.fmt(cx.margin)))
                            .arg(QString::fromStdString(PRECISION.fmt(cx.w)));
                        break;
                    }
                }
            }
            m_card2->setText(QString("GM: %1 dB%2\n@ ω_pc = %3 rad/s%4")
                .arg(QString::fromStdString(PRECISION.fmt(res.gm_db, false, false, "∞")))
                .arg(pc_multi)
                .arg(QString::fromStdString(PRECISION.fmt(res.w_pc, false, false, "None")))
                .arg(pc_extra));

            // Card 3: Exact Closed-Loop Mr & -3dB BW + Open-Loop -7dB BW graphical estimate
            QString ol_bw_line = res.w_ol_bw_approx.has_value()
                ? QString("\nOL -7dB Est: %1 r/s").arg(QString::fromStdString(PRECISION.fmt(res.w_ol_bw_approx.value())))
                : "";
            m_card3->setText(QString("CL Mr: %1 dB (@ %2 r/s)\nCL -3dB BW: %3 r/s%4")
                .arg(QString::fromStdString(PRECISION.fmt(res.mr_db)))
                .arg(QString::fromStdString(PRECISION.fmt(res.w_peak)))
                .arg(QString::fromStdString(PRECISION.fmt(res.w_bw, false, false, "N/A")))
                .arg(ol_bw_line));

            // Card 5: Bode 2nd-Order Transient Estimates (zeta, %OS, wn, Ts, Tp)
            if (!res.cl_stable) {
                m_card5->setText("Unstable Closed-Loop\n(Transient N/A)");
            } else if (!res.est_zeta.has_value()) {
                m_card5->setText(res.w_gc.has_value() ? "Overdamped (PM ≥ 90°)\n%OS ≈ 0%"
                                                      : "No 0 dB Gain Crossover\n(Use Tab 2 for exact sim)");
            } else {
                QString l1 = QString("ζ ≈ %1  |  %OS ≈ %2%")
                    .arg(QString::fromStdString(PRECISION.fmt(res.est_zeta.value())))
                    .arg(QString::fromStdString(PRECISION.fmt(res.est_os_pct.value_or(0.0))));
                QString l2 = res.est_ts.has_value()
                    ? QString("Ts ≈ %1 s  |  Tp ≈ %2")
                        .arg(QString::fromStdString(PRECISION.fmt(res.est_ts.value())))
                        .arg(res.est_tp.has_value() ? (QString::fromStdString(PRECISION.fmt(res.est_tp.value())) + " s") : "N/A")
                    : QString("ω_BW N/A (Ts, Tp N/A)");
                QString l3 = res.est_wn.has_value()
                    ? QString("\nωn ≈ %1 rad/s").arg(QString::fromStdString(PRECISION.fmt(res.est_wn.value())))
                    : "";
                m_card5->setText(l1 + "\n" + l2 + l3);
            }

            // Card 6: System Type N, Static Error Constants (Kp, Kv, Ka) & Steady-State Error e_ss
            QString k_const_s;
            if (res.sys_type <= 0)      k_const_s = "Kp = " + fmtValInf(res.kp_stat);
            else if (res.sys_type == 1) k_const_s = "Kv = " + fmtValInf(res.kv_stat);
            else                        k_const_s = "Ka = " + fmtValInf(res.ka_stat);

            if (!res.cl_stable) {
                m_card6->setText(QString("Type %1  |  %2\ne_ss: Unstable").arg(res.sys_type).arg(k_const_s));
            } else if (res.is_unity_fb) {
                m_card6->setText(QString("Type %1  |  %2\nStep e_ss: %3  |  Ramp: %4")
                    .arg(res.sys_type)
                    .arg(k_const_s)
                    .arg(fmtOptInf(res.ess_step))
                    .arg(fmtOptInf(res.ess_ramp)));
            } else {
                m_card6->setText(QString("Type %1 (H≠1)  |  %2\nSys Step e_ss: %3\nActuating 1/(1+Kp): %4")
                    .arg(res.sys_type)
                    .arg(k_const_s)
                    .arg(fmtOptInf(res.ess_step))
                    .arg(fmtOptInf(res.ea_ss_step)));
            }
        } else {
            // Discrete Mode Banner & Telemetry
            if (m_card5_title) m_card5_title->setText("FILTER GAIN SPAN");
            if (m_card6_title) m_card6_title->setText("SAMPLING & STABILITY");

            double w_nyq = PI / std::max(model->ts, 1e-5);
            if (!res.cl_stable) {
                bg = Theme::BANNER_ERR_BG; bd = Theme::BANNER_ERR_BD; fg = Theme::BANNER_ERR_FG;
                banner_title->setText(QString("✖ UNSTABLE DIGITAL FILTER (max|z| = %1 ≥ 1)")
                                      .arg(QString::fromStdString(PRECISION.fmt(res.max_z_pole_mag))));
            } else {
                banner_title->setText(QString("✔ STABLE DIGITAL FILTER (max|z| = %1 < 1)")
                                      .arg(QString::fromStdString(PRECISION.fmt(res.max_z_pole_mag))));
            }
            banner_right->setText(QString("ω_N = %1 r/s (Ts = %2 s)")
                .arg(QString::fromStdString(PRECISION.fmt(w_nyq)))
                .arg(QString::fromStdString(PRECISION.fmt(model->ts))));

            double nyq_db = res.mag_db.empty() ? 0.0 : res.mag_db.back();
            banner_sub->setText(QString("DC Gain |H(1)|: %1 dB   •   Nyquist Gain |H(-1)|: %2 dB")
                .arg(QString::fromStdString(PRECISION.fmt(res.dc_gain_db, false, false, "-∞")))
                .arg(QString::fromStdString(PRECISION.fmt(nyq_db))));

            m_card1->setText(QString("DC Gain (ω=0): %1 dB\nNyquist (π/Ts): %2 dB")
                .arg(QString::fromStdString(PRECISION.fmt(res.dc_gain_db, false, false, "-∞")))
                .arg(QString::fromStdString(PRECISION.fmt(nyq_db))));

            m_card2->setText(QString("Nyquist ω_N: %1 r/s\nf_s/2 = %2 Hz")
                .arg(QString::fromStdString(PRECISION.fmt(w_nyq)))
                .arg(QString::fromStdString(PRECISION.fmt(0.5 / std::max(model->ts, 1e-5)))));

            m_card3->setText(QString("Peak: %1 dB (@ %2 r/s)\n-3dB Cutoff: %3 rad/s")
                .arg(QString::fromStdString(PRECISION.fmt(res.peak_mag_db)))
                .arg(QString::fromStdString(PRECISION.fmt(res.w_peak)))
                .arg(QString::fromStdString(PRECISION.fmt(res.w_bw, false, false, "N/A"))));

            m_card5->setText(QString("-3dB Ref: %1 dB\nLinear |H| @ Cursor: %2")
                .arg(QString::fromStdString(PRECISION.fmt(res.bw_ref_db)))
                .arg(QString::fromStdString(PRECISION.fmt(std::abs(res.cursor_c)))));

            m_card6->setText(QString("Ts = %1 s  (fs = %2 Hz)\nmax|z_pole| = %3")
                .arg(QString::fromStdString(PRECISION.fmt(model->ts)))
                .arg(QString::fromStdString(PRECISION.fmt(1.0 / std::max(model->ts, 1e-5))))
                .arg(QString::fromStdString(PRECISION.fmt(res.max_z_pole_mag))));
        }

        const char* sym = (m_idx == 0) ? "L" : ((m_idx == 1) ? "T" : "H");
        m_card4->setText(QString("ω = %1 rad/s\n|%2| = %3 dB (%4)  |  ∠%2 = %5°")
            .arg(QString::fromStdString(PRECISION.fmt(res.cursor_w)))
            .arg(sym)
            .arg(QString::fromStdString(PRECISION.fmt(res.cursor_mag_db)))
            .arg(QString::fromStdString(PRECISION.fmt(std::abs(res.cursor_c))))
            .arg(QString::fromStdString(PRECISION.fmt(res.cursor_phase_deg))));

        margin_banner->setStyleSheet(QString("QFrame { background-color: %1; border: 1.5px solid %2; border-radius: 5px; }").arg(bg, bd));
        banner_title->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border:none;").arg(fg));
        banner_right->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; font-size: 11px; border:none;").arg(Theme::TEXT_PRIMARY));
        banner_sub->setStyleSheet(QString("color: %1; font-size: 10px; border:none;").arg(Theme::TEXT_SECONDARY));

        if (m_idx != 2 && last_k_design.ok) {
            runBodeGainDesigner();
        }

        canvas->update();
        if (notify) model->notify("freq_resp");
    }
};