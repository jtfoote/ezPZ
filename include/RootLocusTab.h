#pragma once
#include "DesignParametersDialog.h"
#include <QPointer>


class RootLocusTab : public QWidget {
    Q_OBJECT
public:
    SharedSystemModel* model;
    std::function<void(double)> onSendGainToPid;

    QLineEdit *num_edit, *den_edit, *tp_v1_edit, *tp_v2_edit, *tol_edit;
    QLabel *tp_lbl1, *tp_lbl2, *poly_status_lbl;
    MathFormulaWidget* tf_math_w;
    PoleZeroEditorCard *poles_card, *zeros_card;
    QRadioButton *cart_radio, *polar_radio;
    QCheckBox* chk_tp_show = nullptr;
    QCheckBox* chk_ghost_rl = nullptr;
    std::vector<Complex> saved_uncomp_poles;
    std::vector<Complex> saved_uncomp_zeros;
    double saved_uncomp_gain = 1.0;
    bool is_polar_mode = false;

    QFrame* rl_banner;
    QLabel *banner_title, *banner_right, *banner_sub;
    QLabel *val_angle, *val_mag, *val_gain;
    ComplexPlaneCanvas* canvas;
    QCheckBox *chk_ts_spec, *chk_tp_spec, *chk_zeta_spec, *chk_live_k;
    QLineEdit *edit_ts_spec, *edit_tp_spec, *edit_zeta_spec, *edit_live_k;
    QSlider *slider_live_k;
    QLabel *live_k_poles_lbl;

    QLineEdit* edit_max_k;
    std::map<std::string, bool> rl_lock_map = {
        {"kp", false}, {"kd", true}, {"ki", true}, {"os_pct", true},
        {"zeta", false}, {"wn", false}, {"ts", false}, {"tp", false},
        {"tr", false}, {"sigma_d", false}, {"omega_d", false}, {"ess", false}, {"rel_err_pct", false}
    };
    std::map<std::string, double> rl_input_map = {
        {"kp", 1.5}, {"kd", 0.0}, {"ki", 0.0}, {"os_pct", 20.0},
        {"zeta", 0.456}, {"wn", 5.48}, {"ts", 1.60}, {"tp", 0.64},
        {"tr", 0.34}, {"sigma_d", 2.50}, {"omega_d", 4.88}, {"ess", 0.20}, {"rel_err_pct", 20.0}
    };

    double last_gain = 1.0;
    bool updating_ui = false;
    FeedbackConfigBar* fb_bar;

    QComboBox *locus_param_combo = nullptr, *vary_pole_combo = nullptr;
    QLineEdit *edit_fixed_k0 = nullptr;
    QLabel *lbl_vary_pole = nullptr, *lbl_fixed_k0 = nullptr, *gain_title_lbl = nullptr;

    CompensatorConfigCard* comp_card = nullptr;

    QCheckBox* chk_2nd_order = nullptr;
    QLabel* second_order_lbl = nullptr;
    QPointer<DesignParametersDialog> dlg;

    RootLocusTab(SharedSystemModel* m, std::function<void(double)> send_cb, QWidget* parent = nullptr)
        : QWidget(parent), model(m), onSendGainToPid(std::move(send_cb))
    {
        auto* root_layout = new QHBoxLayout(this);
        root_layout->setContentsMargins(0, 0, 0, 0);
        auto* splitter = new QSplitter(Qt::Horizontal, this);
        root_layout->addWidget(splitter);

        auto* left_w = new QWidget();
        auto* left_v = new QVBoxLayout(left_w);
        left_v->setContentsMargins(0, 0, 0, 0);
        left_v->setSpacing(0);

        const QString neutral_chk_ss = QString(
            "QCheckBox { color: %1; font-weight: bold; font-size: 10px; border: none; }"
        ).arg(Theme::TEXT_SECONDARY);

        // 1. Plant G(s) Polynomial & Pole-Zero Section
        auto* poly_card = makeCard();
        auto* poly_l = new QVBoxLayout(poly_card);
        poly_l->setContentsMargins(10, 8, 10, 8);
        poly_l->setSpacing(5);

        auto* poly_hdr = new QHBoxLayout();
        auto* title_l = makeSectionHeader("Plant  G(s) = Num(s) / Den(s)");
        auto* solve_btn = makeActionBtn("Solve", Theme::TEXT_PRIMARY);
        solve_btn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        poly_hdr->addWidget(title_l, 1); poly_hdr->addWidget(solve_btn);
        poly_l->addLayout(poly_hdr);

        auto* pflow = new FlowLayout(nullptr, 0, 8, 4);
        auto makePolyPair = [&](const QString& lbl_txt, QLineEdit*& ed, const QString& init_val) {
            auto* w = new QWidget();
            w->setMinimumWidth(155);
            auto* hl = new QHBoxLayout(w);
            hl->setContentsMargins(0, 0, 0, 0);
            hl->setSpacing(5);
            auto* l = new QLabel(lbl_txt);
            l->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; font-size: 11px; border: none;").arg(Theme::TEXT_SECONDARY));
            ed = makeDarkEntry(init_val, 80);
            hl->addWidget(l);
            hl->addWidget(ed, 1);
            return w;
        };
        pflow->addWidget(makePolyPair("Num(s):", num_edit, QString::fromStdString(formatPolynomialFromRoots(model->zeros, "s"))));
        pflow->addWidget(makePolyPair("Den(s):", den_edit, QString::fromStdString(formatPolynomialFromRoots(model->poles, "s"))));
        poly_l->addLayout(pflow);

        poly_status_lbl = new QLabel("");
        poly_status_lbl->setStyleSheet(QString("color: %1; font-size: 10px; border: none;").arg(Theme::TEXT_MUTED));
        poly_status_lbl->setWordWrap(true);
        poly_status_lbl->setVisible(false);
        poly_l->addWidget(poly_status_lbl);

        // Editable G(s) Poles (×) & G(s) Zeros (○) Tables
        auto* pz_row = new QHBoxLayout();
        pz_row->setContentsMargins(0, 2, 0, 2);
        pz_row->setSpacing(6);
        poles_card = new PoleZeroEditorCard("G(s) Poles (×)", Theme::ACCENT_POLE, -1.0);
        zeros_card = new PoleZeroEditorCard("G(s) Zeros (○)", Theme::ACCENT_ZERO, -3.0);
        poles_card->peer_card = zeros_card;
        zeros_card->peer_card = poles_card;
        poles_card->syncHeightWithPeer();
        pz_row->addWidget(poles_card, 1);
        pz_row->addWidget(zeros_card, 1);
        poly_l->addLayout(pz_row);

        // Feedback Path H(s)
        fb_bar = new FeedbackConfigBar("s", "H");
        poly_l->addWidget(fb_bar);
        fb_bar->onChanged = [this]() {
            if (updating_ui) return;
            fb_bar->syncToModelS(model);
            evaluateCurrent(true);
        };

        // Combined LaTeX Transfer Function Display
        tf_math_w = new MathFormulaWidget("", QColor(Theme::ACCENT_ZERO), QColor(Theme::BG_INPUT), 10);
        poly_l->addWidget(tf_math_w);
        left_v->addWidget(poly_card);

        // 2. Controller / Compensator C(s) Section
        comp_card = new UnifiedControllerCard();
        left_v->addWidget(comp_card);
        comp_card->onChanged = [this]() {
            if (updating_ui) return;
            comp_card->syncToModelS(model);
            if (model->isControllerEnabledS() && chk_ghost_rl && !chk_ghost_rl->isChecked()) {
                updating_ui = true;
                chk_ghost_rl->setChecked(true);
                updating_ui = false;
            }
            evaluateCurrent(true);
        };

        // 3. s-Plane Spec Lines & Gain Explorer Section
        auto* spec_card = makeCard();
        auto* spec_l = new QVBoxLayout(spec_card);
        spec_l->setContentsMargins(10, 8, 10, 8);
        spec_l->setSpacing(5);

        auto* spec_title = makeSectionHeader("Spec Lines & Gain Explorer");
        spec_l->addWidget(spec_title);

        auto* sp_grid = new QGridLayout();
        sp_grid->setHorizontalSpacing(6);
        auto makeSpecChkStyle = [](const QString& active_col) {
            return QString(
                "QCheckBox { color: %1; font-weight: bold; font-size: 10px; border: none; }"
                "QCheckBox:checked { color: %2; }"
            ).arg(Theme::TEXT_PRIMARY, active_col);
        };

        chk_ts_spec   = new QCheckBox("Ts (s):");
        chk_ts_spec->setStyleSheet(makeSpecChkStyle(Theme::ACCENT_ZERO));
        edit_ts_spec  = makeDarkEntry("2.0", 48);

        chk_tp_spec   = new QCheckBox("Tp (s):");
        chk_tp_spec->setStyleSheet(makeSpecChkStyle(Theme::ACCENT_IMAG));
        edit_tp_spec  = makeDarkEntry("1.0", 48);

        chk_zeta_spec = new QCheckBox("ζ / %OS:");
        chk_zeta_spec->setStyleSheet(makeSpecChkStyle(Theme::ACCENT_ARROW));
        edit_zeta_spec = makeDarkEntry("0.707", 48);
        edit_zeta_spec->setToolTip("Enter damping ratio ζ (0..1) OR percent overshoot ending with % (e.g. 25%)");

        sp_grid->addWidget(chk_ts_spec,   0, 0); sp_grid->addWidget(edit_ts_spec,   0, 1);
        sp_grid->addWidget(chk_tp_spec,   0, 2); sp_grid->addWidget(edit_tp_spec,   0, 3);
        sp_grid->addWidget(chk_zeta_spec, 0, 4); sp_grid->addWidget(edit_zeta_spec, 0, 5);
        spec_l->addLayout(sp_grid);

        auto* mode_row = new QHBoxLayout();
        auto* mode_lbl = new QLabel("Sweep:");
        mode_lbl->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
        locus_param_combo = new QComboBox();
        locus_param_combo->addItems({
            "Vary Loop Gain K  (Standard Root Locus)",
            "Vary Pole Location s = -a  (Fixed Gain K₀)"
        });
        locus_param_combo->setStyleSheet(QString("background-color: %1; color: %2; border: 1px solid %3; border-radius: 2px; padding: 2px 4px; font-weight: bold; font-size: 10px;")
                                         .arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY, Theme::BORDER_INPUT));

        lbl_vary_pole = new QLabel("Pole:");
        lbl_vary_pole->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
        vary_pole_combo = new QComboBox();
        vary_pole_combo->setStyleSheet(QString("background-color: %1; color: %2; border: 1px solid %3; border-radius: 2px; padding: 2px 4px; font-family: Monospace; font-size: 10px;")
                                       .arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY, Theme::BORDER_INPUT));

        lbl_fixed_k0 = new QLabel("K₀:");
        lbl_fixed_k0->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
        edit_fixed_k0 = makeDarkEntry("10.0", 48);

        lbl_vary_pole->setVisible(false);
        vary_pole_combo->setVisible(false);
        lbl_fixed_k0->setVisible(false);
        edit_fixed_k0->setVisible(false);

        mode_row->addWidget(mode_lbl);
        mode_row->addWidget(locus_param_combo, 1);
        mode_row->addWidget(lbl_vary_pole);
        mode_row->addWidget(vary_pole_combo);
        mode_row->addWidget(lbl_fixed_k0);
        mode_row->addWidget(edit_fixed_k0);
        spec_l->addLayout(mode_row);

        auto* k_row = new QHBoxLayout();
        chk_live_k = new QCheckBox("Vary Gain K (CL):");
        chk_live_k->setStyleSheet(neutral_chk_ss);
        edit_live_k = makeDarkEntry("1.0", 54);
        edit_live_k->setFixedWidth(64);
        k_row->addWidget(chk_live_k);
        k_row->addWidget(edit_live_k);
        k_row->addStretch(1);
        spec_l->addLayout(k_row);

        auto* k_slider_row = new QHBoxLayout();
        slider_live_k = new QSlider(Qt::Horizontal);
        slider_live_k->setRange(0, 1000);
        slider_live_k->setValue(100);
        auto* max_k_lbl = new QLabel("Max K:");
        max_k_lbl->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
        edit_max_k = makeDarkEntry(QString::number(model->max_k_slider, 'g', 4), 48);
        edit_max_k->setFixedWidth(56);

        k_slider_row->addWidget(slider_live_k, 1);
        k_slider_row->addWidget(max_k_lbl);
        k_slider_row->addWidget(edit_max_k);
        spec_l->addLayout(k_slider_row);

        auto* d_row = new QHBoxLayout();
        chk_2nd_order = new QCheckBox("2nd-Ord Check");
        chk_2nd_order->setChecked(false);
        chk_2nd_order->setToolTip("Toggle 2nd-Order Dominance Overlay (-5σd Boundary, Dominant Pair Rings, & Dipoles)");
        chk_2nd_order->setStyleSheet(neutral_chk_ss);
        auto* rl_params_btn = makeActionBtn("Design Parameters", Theme::TEXT_PRIMARY);
        d_row->addWidget(chk_2nd_order);
        d_row->addWidget(rl_params_btn);
        d_row->addStretch();
        spec_l->addLayout(d_row);

        live_k_poles_lbl = new QLabel("");
        live_k_poles_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; border: none;").arg(Theme::TEXT_SECONDARY));
        live_k_poles_lbl->setWordWrap(true);
        live_k_poles_lbl->setVisible(false);
        spec_l->addWidget(live_k_poles_lbl);

        second_order_lbl = new QLabel("");
        second_order_lbl->setWordWrap(true);
        second_order_lbl->setVisible(false);
        spec_l->addWidget(second_order_lbl);

        left_v->addWidget(spec_card);

        // 4. Test Point s & Cartesian / Polar Switcher Section
        auto* tp_card = makeCard();
        auto* tp_l = new QVBoxLayout(tp_card);
        tp_l->setContentsMargins(10, 8, 10, 8);
        tp_l->setSpacing(5);

        auto* tp_hdr = new QHBoxLayout();
        auto* tp_title = makeSectionHeader("Test Point  s");
        cart_radio  = new QRadioButton("Cartesian"); cart_radio->setChecked(true);
        polar_radio = new QRadioButton("Polar");
        for (auto* rb : {cart_radio, polar_radio}) {
            rb->setStyleSheet(QString("QRadioButton { color: %1; font-weight: bold; font-size: 10px; border: none; }").arg(Theme::TEXT_SECONDARY));
        }
        tp_hdr->addWidget(tp_title); tp_hdr->addStretch(); tp_hdr->addWidget(cart_radio); tp_hdr->addWidget(polar_radio);
        tp_l->addLayout(tp_hdr);

        auto* tp_grid = new QGridLayout();
        tp_lbl1 = new QLabel("Real (σ)");   tp_lbl1->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
        tp_lbl2 = new QLabel("Imag (jω)");  tp_lbl2->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
        auto* l_tl = new QLabel("Tol (±°)"); l_tl->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
        tp_v1_edit = makeDarkEntry(QString::number(model->test_point.real()));
        tp_v2_edit = makeDarkEntry(QString::number(model->test_point.imag()));
        tol_edit   = makeDarkEntry(QString::number(model->rl_tol_deg), 60);
        tp_grid->addWidget(tp_lbl1, 0, 0); tp_grid->addWidget(tp_v1_edit, 1, 0);
        tp_grid->addWidget(tp_lbl2, 0, 1); tp_grid->addWidget(tp_v2_edit, 1, 1);
        tp_grid->addWidget(l_tl,    0, 2); tp_grid->addWidget(tol_edit,   1, 2);
        tp_l->addLayout(tp_grid);
        left_v->addWidget(tp_card);

        // 5. Evaluation Results Section
        auto* res_card = makeCard();
        auto* res_l = new QVBoxLayout(res_card);
        res_l->setContentsMargins(10, 8, 10, 8);
        res_l->setSpacing(6);

        auto* res_hdr = new QHBoxLayout();
        auto* res_title = makeSectionHeader("Evaluation");
        auto* send_btn = makeActionBtn("Send Gain to Sim", Theme::TEXT_PRIMARY);
        send_btn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        res_hdr->addWidget(res_title); res_hdr->addStretch(); res_hdr->addWidget(send_btn);
        res_l->addLayout(res_hdr);

        rl_banner = new QFrame();
        rl_banner->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        auto* b_l = new QVBoxLayout(rl_banner);
        b_l->setContentsMargins(10, 6, 10, 6);
        b_l->setSpacing(2);
        auto* b_top = new QHBoxLayout();
        banner_title = new QLabel("ON ROOT LOCUS");
        banner_right = new QLabel("Δθ = 0.00°");
        b_top->addWidget(banner_title); b_top->addStretch(); b_top->addWidget(banner_right);
        banner_sub = new QLabel("Satisfies ∠G(s) = ±180°(2k+1)");
        banner_sub->setWordWrap(true);
        b_l->addLayout(b_top);
        b_l->addWidget(banner_sub);
        res_l->addWidget(rl_banner);

        auto* m_grid = new QHBoxLayout();
        m_grid->setSpacing(8);
        auto makeMetric = [&](const QString& lbl, QLabel*& out_lbl, QLabel** out_title = nullptr) {
            auto* box = new QFrame();
            box->setStyleSheet(QString("QFrame { background-color: %1; border: none; border-top: 1px solid %2; border-radius: 0px; }")
                               .arg(Theme::BG_PANEL, Theme::BORDER_PANEL));
            auto* vl = new QVBoxLayout(box);
            vl->setContentsMargins(2, 5, 2, 2);
            vl->setSpacing(2);
            auto* t = new QLabel(lbl);
            t->setStyleSheet(QString("color: %1; font-size: 9px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
            if (out_title) *out_title = t;
            out_lbl = new QLabel("—");
            out_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 12px; font-weight: bold; border: none;").arg(Theme::TEXT_PRIMARY));
            vl->addWidget(t);
            vl->addWidget(out_lbl);
            m_grid->addWidget(box, 1);
        };
        makeMetric("NET ANGLE (deg)", val_angle);
        makeMetric("MAGNITUDE |G(s)|", val_mag);
        makeMetric("GAIN K = 1/|G(s)|", val_gain, &gain_title_lbl);
        res_l->addLayout(m_grid);
        left_v->addWidget(res_card);
        left_v->addStretch();

        // Right Plot Panel (Flush Header Strip + Full-Bleed Canvas)
        auto* right_pane = new QWidget();
        auto* right_l = new QVBoxLayout(right_pane);
        right_l->setContentsMargins(0, 0, 0, 0);
        right_l->setSpacing(0);

        auto* plot_hdr_bar = new QFrame();
        plot_hdr_bar->setStyleSheet(QString(
            "QFrame { background-color: %1; border: none; border-bottom: 1px solid %2; border-radius: 0px; }"
        ).arg(Theme::BG_PANEL_ALT, Theme::BORDER_PANEL));
        auto* plot_hdr_v = new QVBoxLayout(plot_hdr_bar);
        plot_hdr_v->setContentsMargins(10, 6, 10, 6);
        plot_hdr_v->setSpacing(4);

        auto* plot_top_row = new QHBoxLayout();
        plot_top_row->setContentsMargins(0, 0, 0, 0);
        auto* plot_title = new QLabel("Complex s-Plane Root Locus");
        plot_title->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 12px; border: none;").arg(Theme::TEXT_PRIMARY));
        auto* fit_btn = makeActionBtn("Fit View", Theme::TEXT_PRIMARY, Theme::BG_PANEL);
        fit_btn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        auto* toggle_panel_btn = makeActionBtn("«", Theme::TEXT_SECONDARY, Theme::BG_PANEL);
        toggle_panel_btn->setFixedWidth(26);
        toggle_panel_btn->setToolTip("Hide / Show Inspector Panel (Ctrl+B)");
        plot_top_row->addWidget(toggle_panel_btn);
        plot_top_row->addWidget(plot_title);
        plot_top_row->addStretch();
        plot_top_row->addWidget(fit_btn);
        plot_hdr_v->addLayout(plot_top_row);

        const QString overlay_chk_ss = QString(
            "QCheckBox { color: %1; font-weight: bold; font-size: 11px; border: none; }"
        ).arg(Theme::TEXT_SECONDARY);

        auto* chk_rl  = new QCheckBox("Root Locus");   chk_rl->setChecked(true);  chk_rl->setStyleSheet(overlay_chk_ss);
        auto* chk_as  = new QCheckBox("Asymptotes");   chk_as->setChecked(true);  chk_as->setStyleSheet(overlay_chk_ss);
        auto* chk_brk = new QCheckBox("Breakaway");    chk_brk->setChecked(true); chk_brk->setStyleSheet(overlay_chk_ss);
        auto* chk_jw  = new QCheckBox("jω Crossings"); chk_jw->setChecked(true);  chk_jw->setStyleSheet(overlay_chk_ss);
        auto* chk_dep = new QCheckBox("Dep/Arr ∠");    chk_dep->setChecked(true); chk_dep->setStyleSheet(overlay_chk_ss);
        chk_tp_show   = new QCheckBox("Test Point");   chk_tp_show->setChecked(true); chk_tp_show->setStyleSheet(overlay_chk_ss);
        chk_ghost_rl  = new QCheckBox("Ghost RL");     chk_ghost_rl->setChecked(false); chk_ghost_rl->setStyleSheet(overlay_chk_ss);
        chk_ghost_rl->setToolTip("Overlay the uncompensated G(s)H(s) locus as a dashed reference curve.");

        auto* chk_flow = new FlowLayout(nullptr, 0, 12, 4);
        chk_flow->addWidget(chk_ghost_rl);
        chk_flow->addWidget(chk_rl);
        chk_flow->addWidget(chk_as);
        chk_flow->addWidget(chk_brk);
        chk_flow->addWidget(chk_jw);
        chk_flow->addWidget(chk_dep);
        chk_flow->addWidget(chk_tp_show);
        plot_hdr_v->addLayout(chk_flow);
        right_l->addWidget(plot_hdr_bar);

        canvas = new ComplexPlaneCanvas(false);
        attachSvgExportMenu(canvas, "s_plane_root_locus.svg");
        attachCanvasZoomShortcuts(this, canvas);
        right_l->addWidget(canvas, 1);

        auto* left_scroll = wrapInLeftScroll(left_w, 220);
        configureMainSplitter(splitter, left_scroll, right_pane);
        auto toggleInspector = [left_scroll, toggle_panel_btn]() {
            bool show = !left_scroll->isVisible();
            left_scroll->setVisible(show);
            toggle_panel_btn->setText(show ? "«" : "»");
        };
        connect(toggle_panel_btn, &QPushButton::clicked, this, toggleInspector);
        auto* sc_panel = new QShortcut(QKeySequence(QKeyCombination(Qt::ControlModifier, Qt::Key_B)), this);
        connect(sc_panel, &QShortcut::activated, this, toggleInspector);

        // Connections
        connect(solve_btn, &QPushButton::clicked, this, &RootLocusTab::applyPolyNumDen);
        connect(num_edit, &QLineEdit::returnPressed, this, &RootLocusTab::applyPolyNumDen);
        connect(den_edit, &QLineEdit::returnPressed, this, &RootLocusTab::applyPolyNumDen);

        poles_card->onValuesChanged = [this]() {
            if (updating_ui) return;
            model->poles = poles_card->getValues();
            den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->poles, "s")));
            evaluateCurrent(true);
            refreshVaryPoleCombo();
        };
        zeros_card->onValuesChanged = [this]() {
            if (updating_ui) return;
            model->zeros = zeros_card->getValues();
            std::string monic_num = formatPolynomialFromRoots(model->zeros, "s");
            if (std::abs(model->plant_gain - 1.0) > 1e-9) {
                monic_num = model->zeros.empty()
                    ? PRECISION.fmt(model->plant_gain)
                    : (PRECISION.fmt(model->plant_gain) + " * (" + monic_num + ")");
            }
            num_edit->setText(QString::fromStdString(monic_num));
            evaluateCurrent(true);
        };

        connect(cart_radio, &QRadioButton::toggled, this, [this](bool checked) {
            if (updating_ui) return;
            onCoordModeSwitch(!checked);
        });

        auto evalFn = [this]() { if (!updating_ui) evaluateCurrent(false); };
        connect(tp_v1_edit, &QLineEdit::textEdited, this, evalFn);
        connect(tp_v2_edit, &QLineEdit::textEdited, this, evalFn);
        connect(tol_edit,   &QLineEdit::textEdited, this, evalFn);
        connect(chk_rl, &QCheckBox::toggled, this, [this](bool v) { canvas->show_locus = v; canvas->update(); });
        connect(chk_as, &QCheckBox::toggled, this, [this](bool v) { canvas->show_asymp = v; canvas->update(); });
        connect(fit_btn, &QPushButton::clicked, this, [this]() { canvas->resetView(); });
        connect(chk_brk, &QCheckBox::toggled, this, [this](bool v) { canvas->show_breakaway = v; canvas->update(); });
        connect(chk_jw,  &QCheckBox::toggled, this, [this](bool v) { canvas->show_jw_crossings = v; canvas->update(); });
        connect(chk_dep, &QCheckBox::toggled, this, [this](bool v) { canvas->show_dep_arr_angles = v; canvas->update(); });
        connect(chk_tp_show, &QCheckBox::toggled, this, [this, tp_card, res_card](bool v) {
            canvas->show_test_point = v;
            tp_card->setEnabled(v);
            res_card->setEnabled(v);
            canvas->update();
        });
        connect(chk_ghost_rl, &QCheckBox::toggled, this, [this](bool v) {
            canvas->show_ghost_locus = v;
            if (v) {
                canvas->ghost_poles = model->uncompensatedLoopPolesS();
                canvas->ghost_zeros = model->uncompensatedLoopZerosS();
            }
            canvas->update();
        });
        connect(send_btn, &QPushButton::clicked, this, [this]() {
            if (!std::isfinite(last_gain) || last_gain < 0.0) return;

            int vary_idx = (vary_pole_combo && vary_pole_combo->currentData().isValid())
                ? vary_pole_combo->currentData().toInt()
                : -1;
            bool is_pole_sweep = (locus_param_combo && locus_param_combo->currentIndex() == 1 &&
                                  vary_idx >= 0 && vary_idx < static_cast<int>(model->poles.size()));

            if (is_pole_sweep) {
                double fixed_k0 = edit_fixed_k0
                    ? std::max(0.0, parseNumericInput(edit_fixed_k0->text().toStdString(), 10.0))
                    : 10.0;

                model->poles[vary_idx] = Complex(-last_gain, 0.0);
                model->plant_gain = fixed_k0;

                updating_ui = true;
                poles_card->setValues(model->poles);
                den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->poles, "s")));
                refreshVaryPoleCombo();
                updating_ui = false;
                evaluateCurrent(true);

                if (onSendGainToPid) onSendGainToPid(fixed_k0);
            } else {
                if (locus_param_combo && locus_param_combo->currentIndex() == 1 && vary_idx < 0) return;
                model->applyRootLocusLoopGainS(last_gain);
                if (comp_card) comp_card->loadFromModelS(model);
                if (onSendGainToPid) onSendGainToPid(last_gain);
            }
        });

        canvas->onPointSelected = [this](Complex pt) {
            if (chk_tp_show && !chk_tp_show->isChecked()) return;
            updating_ui = true;
            if (!is_polar_mode) {
                tp_v1_edit->setText(QString::number(pt.real(), 'g', 7));
                tp_v2_edit->setText(QString::number(pt.imag(), 'g', 7));
            } else {
                tp_v1_edit->setText(QString::number(std::abs(pt), 'g', 7));
                tp_v2_edit->setText(QString::number(std::arg(pt) * 180.0 / PI, 'g', 7));
            }
            updating_ui = false;
            evaluateCurrent(false);
        };

        auto updateSpecsAndK = [this]() {
            if (updating_ui) return;
            evaluateCurrent(false);
        };
        connect(chk_ts_spec,   &QCheckBox::toggled, this, updateSpecsAndK);
        connect(chk_tp_spec,   &QCheckBox::toggled, this, updateSpecsAndK);
        connect(chk_zeta_spec, &QCheckBox::toggled, this, updateSpecsAndK);
        connect(chk_live_k,    &QCheckBox::toggled, this, updateSpecsAndK);

        // Auto-check Ts, Tp, and ζ/%OS when the user edits their value
        connect(edit_ts_spec, &QLineEdit::textEdited, this, [this]() {
            if (updating_ui) return;
            if (!chk_ts_spec->isChecked()) {
                QSignalBlocker blk(chk_ts_spec);
                chk_ts_spec->setChecked(true);
            }
            evaluateCurrent(false);
        });
        connect(edit_tp_spec, &QLineEdit::textEdited, this, [this]() {
            if (updating_ui) return;
            if (!chk_tp_spec->isChecked()) {
                QSignalBlocker blk(chk_tp_spec);
                chk_tp_spec->setChecked(true);
            }
            evaluateCurrent(false);
        });
        connect(edit_zeta_spec, &QLineEdit::textEdited, this, [this]() {
            if (updating_ui) return;
            if (!chk_zeta_spec->isChecked()) {
                QSignalBlocker blk(chk_zeta_spec);
                chk_zeta_spec->setChecked(true);
            }
            evaluateCurrent(false);
        });

        connect(edit_max_k, &QLineEdit::editingFinished, this, [this]() {
            model->max_k_slider = std::max(1.0, parseNumericInput(edit_max_k->text().toStdString(), 100.0));
            evaluateCurrent(false);
        });

        connect(slider_live_k, &QSlider::valueChanged, this, [this](int val) {
            if (updating_ui) return;
            updating_ui = true;
            double max_k = std::max(1.0, parseNumericInput(edit_max_k->text().toStdString(), model->max_k_slider));
            model->max_k_slider = max_k;
            double norm = val / 1000.0;
            double k_v = max_k * norm * norm;
            edit_live_k->setText(QString::fromStdString(PRECISION.fmt(k_v)));
            chk_live_k->setChecked(true);
            updating_ui = false;
            evaluateCurrent(false);
        });

        connect(edit_live_k, &QLineEdit::editingFinished, this, [this]() {
            if (updating_ui) return;
            double max_k = std::max(1.0, parseNumericInput(edit_max_k->text().toStdString(), model->max_k_slider));
            double k_v = std::max(0.0, parseNumericInput(edit_live_k->text().toStdString(), 1.0));
            if (k_v > max_k) {
                max_k = k_v * 1.25;
                model->max_k_slider = max_k;
                edit_max_k->setText(QString::number(max_k, 'g', 5));
            }
            updating_ui = true;
            int sl_v = static_cast<int>(std::round(std::sqrt(std::min(k_v, max_k) / max_k) * 1000.0));
            slider_live_k->setValue(sl_v);
            chk_live_k->setChecked(true);
            updating_ui = false;
            evaluateCurrent(false);
        });

        connect(chk_2nd_order, &QCheckBox::toggled, this, [this](bool v) {
            second_order_lbl->setVisible(v);
            if (!updating_ui) evaluateCurrent(false);
        });

        connect(locus_param_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
            if (updating_ui) return;
            bool pole_mode = (idx == 1);
            lbl_vary_pole->setVisible(pole_mode);
            vary_pole_combo->setVisible(pole_mode);
            lbl_fixed_k0->setVisible(pole_mode);
            edit_fixed_k0->setVisible(pole_mode);
            chk_live_k->setText(pole_mode ? "Vary Pole a (CL):" : "Vary Gain K (CL):");
            if (gain_title_lbl) gain_title_lbl->setText(pole_mode ? "POLE PARAM a (s = -a)" : "GAIN K = 1/|G(s)|");
            refreshVaryPoleCombo();
            evaluateCurrent(false);
        });

        connect(vary_pole_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
            if (!updating_ui) evaluateCurrent(false);
        });

        connect(edit_fixed_k0, &QLineEdit::editingFinished, this, [this]() {
            if (!updating_ui) evaluateCurrent(false);
        });

        auto applyRlDesign = [this](const ConstraintMatrixAnalysis& ans) {
            model->pid_enabled = true;
            model->kp = ans.solved.at("kp");
            model->ki = ans.solved.at("ki");
            model->kd = ans.solved.at("kd");
            model->setControllerEnabledS(true);
            model->ctrl_view_mode_s = 0;
            model->syncPidGainsToCompensator();
            if (comp_card) comp_card->loadFromModelS(model);
            edit_zeta_spec->setText(QString::fromStdString(PRECISION.fmt(ans.solved.at("zeta"))));
            chk_zeta_spec->setChecked(true);
            if (std::isfinite(ans.solved.at("ts"))) {
                edit_ts_spec->setText(QString::fromStdString(PRECISION.fmt(ans.solved.at("ts"))));
                chk_ts_spec->setChecked(true);
            }
            if (std::isfinite(ans.solved.at("tp"))) {
                edit_tp_spec->setText(QString::fromStdString(PRECISION.fmt(ans.solved.at("tp"))));
                chk_tp_spec->setChecked(true);
            }
            edit_live_k->setText(QString::fromStdString(PRECISION.fmt(model->kp)));
            chk_live_k->setChecked(true);
            evaluateCurrent(true);
        };

        auto openDesignDlg = [this, applyRlDesign](int start_page) {
            if (dlg) {
                dlg->switchSubPage(start_page);
                dlg->raise();
                dlg->activateWindow();
                return;
            }
            rl_input_map["kp"] = model->kp;
            rl_input_map["kd"] = model->kd;
            rl_input_map["ki"] = model->ki;
            dlg = new DesignParametersDialog(
                model, &rl_lock_map, &rl_input_map, applyRlDesign,
                [this](double new_max_k) {
                    edit_max_k->setText(QString::number(new_max_k, 'g', 5));
                },
                this,
                [this](const RootLocusCompensatorResult& comp) {
                    model->comp_enabled_s = true;
                    model->c_zeros.clear();
                    model->c_poles.clear();
                    for (int s = 0; s < std::max(1, comp.stages); ++s) {
                        if (comp.has_zero) model->c_zeros.push_back(Complex(-comp.z_c, 0.0));
                        if (comp.has_pole) model->c_poles.push_back(Complex(-comp.p_c, 0.0));
                    }
                    model->c_gain = comp.k_c;
                    model->c_num_str = formatPolynomialFromRoots(model->c_zeros, "s");
                    model->c_den_str = formatPolynomialFromRoots(model->c_poles, "s");
                    model->setControllerEnabledS(true);
                    model->ctrl_view_mode_s = 1;
                    model->syncCompensatorToPidGains();
                    model->test_point = comp.s_target;

                    updating_ui = true;
                    if (comp_card) comp_card->loadFromModelS(model);
                    if (chk_ghost_rl) chk_ghost_rl->setChecked(true);
                    if (!is_polar_mode) {
                        tp_v1_edit->setText(QString::number(comp.s_target.real(), 'g', 4));
                        tp_v2_edit->setText(QString::number(comp.s_target.imag(), 'g', 4));
                    } else {
                        tp_v1_edit->setText(QString::number(std::abs(comp.s_target), 'g', 4));
                        tp_v2_edit->setText(QString::number(std::arg(comp.s_target) * 180.0 / PI, 'g', 4));
                    }
                    edit_live_k->setText(QString::fromStdString(PRECISION.fmt(comp.k_c)));
                    chk_live_k->setChecked(true);
                    updating_ui = false;

                    evaluateCurrent(true);
                },
                [this]() {
                    model->comp_enabled_s = false;
                    model->setControllerEnabledS(false);
                    updating_ui = true;
                    if (comp_card) comp_card->loadFromModelS(model);
                    if (chk_ghost_rl) chk_ghost_rl->setChecked(false);
                    updating_ui = false;
                    evaluateCurrent(true);
                },
                [this]() {
                    loadFromModel();
                    evaluateCurrent(true);
                }
            );
            dlg->setAttribute(Qt::WA_DeleteOnClose);
            dlg->switchSubPage(start_page);
            dlg->show();
        };

        connect(rl_params_btn, &QPushButton::clicked, this, [openDesignDlg]() {
            openDesignDlg(1); // Page 1: Keep/Change Design Parameters
        });
        comp_card->setSynthesizerCallback([openDesignDlg]() {
            openDesignDlg(2); // Page 2: Root Locus Compensator Synthesizer
        });

        loadFromModel();
    }

    void onCoordModeSwitch(bool to_polar) {
        if (to_polar == is_polar_mode) return;
        double v1 = parseNumericInput(tp_v1_edit->text().toStdString(), 0.0);
        double v2 = parseNumericInput(tp_v2_edit->text().toStdString(), 0.0);
        updating_ui = true;
        if (to_polar) {
            Complex s(v1, v2);
            tp_lbl1->setText("Magnitude |s|");
            tp_lbl2->setText("Angle (deg)");
            tp_v1_edit->setText(QString::number(std::abs(s), 'g', 5));
            tp_v2_edit->setText(QString::number(std::arg(s) * 180.0 / PI, 'g', 5));
        } else {
            Complex s = std::polar(v1, v2 * PI / 180.0);
            tp_lbl1->setText("Real (σ)");
            tp_lbl2->setText("Imag (jω)");
            tp_v1_edit->setText(QString::number(s.real(), 'g', 5));
            tp_v2_edit->setText(QString::number(s.imag(), 'g', 5));
        }
        is_polar_mode = to_polar;
        updating_ui = false;
        evaluateCurrent(true);
    }

    void refreshVaryPoleCombo() {
        if (!vary_pole_combo) return;
        bool prev = updating_ui;
        updating_ui = true;
        int prev_data = vary_pole_combo->currentData().isValid() ? vary_pole_combo->currentData().toInt() : -1;
        vary_pole_combo->clear();
        int restore_combo_idx = 0;
        for (size_t i = 0; i < model->poles.size(); ++i) {
            if (std::abs(model->poles[i].imag()) <= 1e-5) {
                if (static_cast<int>(i) == prev_data) restore_combo_idx = vary_pole_combo->count();
                vary_pole_combo->addItem(
                    QString("p%1 = %2").arg(i + 1).arg(QString::fromStdString(PRECISION.fmt(model->poles[i].real()))),
                    static_cast<int>(i));
            }
        }
        if (vary_pole_combo->count() == 0) {
            vary_pole_combo->addItem("(No real poles)", -1);
        } else {
            vary_pole_combo->setCurrentIndex(restore_combo_idx);
        }
        updating_ui = prev;
    }

    void applyPolyNumDen() {
        try {
            auto p_num = parsePolynomialInput(num_edit->text().toStdString());
            auto p_den = parsePolynomialInput(den_edit->text().toStdString());
            if (std::abs(p_den.leading_gain) <= 1e-14)
                throw std::runtime_error("Divide by zero: Den(s) cannot be 0.");
            if (std::abs(p_num.leading_gain) <= 1e-14)
                throw std::runtime_error("Zero numerator: Num(s) cannot be 0.");
            model->zeros = p_num.roots;
            model->poles = p_den.roots;
            double ratio = p_num.leading_gain / std::max(std::abs(p_den.leading_gain), 1e-12);
            if (std::abs(ratio) > 1e-12) model->plant_gain = ratio;
            poles_card->setValues(model->poles);
            zeros_card->setValues(model->zeros);
            if (model->zeros.size() > model->poles.size()) {
                poly_status_lbl->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::BANNER_WARN_FG));
                poly_status_lbl->setText(QString("Improper G(s): deg(Num)=%1 > deg(Den)=%2 (Non-causal)")
                    .arg(model->zeros.size()).arg(model->poles.size()));
                poly_status_lbl->setVisible(true);
            } else {
                poly_status_lbl->clear();
                poly_status_lbl->setVisible(false);
            }
            refreshVaryPoleCombo();
            if (fb_bar) fb_bar->syncToModelS(model);
            evaluateCurrent(true);
        } catch (const std::exception& e) {
            poly_status_lbl->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::BANNER_ERR_FG));
            poly_status_lbl->setText(QString("Polynomial error: %1").arg(e.what()));
            poly_status_lbl->setVisible(true);
        }
    }

    void loadFromModel() {
        updating_ui = true;
        poles_card->setValues(model->poles);
        zeros_card->setValues(model->zeros);

        std::string monic_num = formatPolynomialFromRoots(model->zeros, "s");
        if (std::abs(model->plant_gain - 1.0) > 1e-9) {
            if (model->zeros.empty()) {
                monic_num = PRECISION.fmt(model->plant_gain);
            } else {
                monic_num = PRECISION.fmt(model->plant_gain) + " * (" + monic_num + ")";
            }
        }
        num_edit->setText(QString::fromStdString(monic_num));
        den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->poles, "s")));

        if (!is_polar_mode) {
            tp_v1_edit->setText(QString::number(model->test_point.real(), 'g', 4));
            tp_v2_edit->setText(QString::number(model->test_point.imag(), 'g', 4));
        } else {
            tp_v1_edit->setText(QString::number(std::abs(model->test_point), 'g', 4));
            tp_v2_edit->setText(QString::number(std::arg(model->test_point) * 180.0 / PI, 'g', 4));
        }
        tol_edit->setText(QString::number(model->rl_tol_deg, 'g', 3));
        fb_bar->loadFromModelS(model);
        if (comp_card) comp_card->loadFromModelS(model);
        if (chk_ghost_rl && model->comp_enabled_s) {
            chk_ghost_rl->setChecked(true);
        }
        updating_ui = false;
        refreshVaryPoleCombo();
        evaluateCurrent(false);
    }

    void evaluateCurrent(bool notify) {
        double v1 = parseNumericInput(tp_v1_edit->text().toStdString(), 0.0);
        double v2 = parseNumericInput(tp_v2_edit->text().toStdString(), 0.0);
        Complex tp = is_polar_mode ? std::polar(v1, v2 * PI / 180.0) : Complex(v1, v2);
        double tol = std::abs(parseNumericInput(tol_edit->text().toStdString(), 0.5));
        model->test_point = tp;
        model->rl_tol_deg = tol;

        auto raw_loop_poles = model->effectiveLoopPolesS();
        auto raw_loop_zeros = model->effectiveLoopZerosS();
        double raw_loop_gain = (std::abs(model->plant_gain) > 1e-15) ? model->plant_gain : 1.0;
        if (!model->unity_feedback_s) {
            raw_loop_gain *= (std::abs(model->h_gain) > 1e-15) ? model->h_gain : 1.0;
        }

        int vary_idx = (vary_pole_combo && vary_pole_combo->currentData().isValid())
            ? vary_pole_combo->currentData().toInt() : -1;
        bool is_pole_sweep = (locus_param_combo && locus_param_combo->currentIndex() == 1 &&
                              vary_idx >= 0 && vary_idx < static_cast<int>(raw_loop_poles.size()));

        // Show poly_status_lbl only for active warnings (improper TF or missing real pole)
        if (model->zeros.size() > model->poles.size()) {
            poly_status_lbl->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::BANNER_WARN_FG));
            poly_status_lbl->setText(QString("Improper G(s): deg(Num)=%1 > deg(Den)=%2 (Non-causal)")
                .arg(model->zeros.size()).arg(model->poles.size()));
            poly_status_lbl->setVisible(true);
        } else if (raw_loop_zeros.size() > raw_loop_poles.size()) {
            poly_status_lbl->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::BANNER_WARN_FG));
            poly_status_lbl->setText(QString("Improper Loop G(s)H(s): deg(Num)=%1 > deg(Den)=%2")
                .arg(raw_loop_zeros.size()).arg(raw_loop_poles.size()));
            poly_status_lbl->setVisible(true);
        } else if (locus_param_combo && locus_param_combo->currentIndex() == 1 && vary_idx < 0) {
            poly_status_lbl->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::BANNER_WARN_FG));
            poly_status_lbl->setText("Vary Pole s = -a requires at least one real pole in G(s). Showing standard K locus.");
            poly_status_lbl->setVisible(true);
        } else if (!poly_status_lbl->text().startsWith("Polynomial error:")) {
            poly_status_lbl->clear();
            poly_status_lbl->setVisible(false);
        }

        double fixed_k0 = edit_fixed_k0 ? std::max(0.0, parseNumericInput(edit_fixed_k0->text().toStdString(), 10.0)) : 10.0;

        std::vector<Complex> loop_poles = raw_loop_poles;
        std::vector<Complex> loop_zeros = raw_loop_zeros;
        double eval_gain = raw_loop_gain;

        if (is_pole_sweep) {
            auto eq = buildPoleSweepSystem(raw_loop_poles, raw_loop_zeros, vary_idx, fixed_k0 * raw_loop_gain);
            loop_poles = eq.eq_poles;
            loop_zeros = eq.eq_zeros;
            eval_gain  = 1.0;
        }

        std::string gs_ltx = fb_bar ? fb_bar->formatActiveLatexS(model, false)
                                    : formatTransferFunctionLatex(model->poles, model->zeros, model->plant_gain, "s", "G");
        if (is_pole_sweep) {
            gs_ltx += " \\; , \\quad \\mathrm{Sweep}\\; p_{" + std::to_string(vary_idx + 1) +
                      "} = -a \\; (K_0 = " + PRECISION.fmt(fixed_k0) + ")";
        }
        tf_math_w->setLatex(QString::fromStdString(gs_ltx));

        auto ev = evaluateTransferFunction(loop_poles, loop_zeros, tp, eval_gain);
        last_gain = ev.rl_gain_k;
        double def = computeAngleDeficiency(ev.angle_deg);
        bool on_rl = ev.at_pole || ev.at_zero || (std::abs(def) <= tol);

        val_angle->setText((ev.at_pole || ev.at_zero) ? "Undefined" : QString::fromStdString(PRECISION.fmt(ev.angle_deg) + "°"));
        val_mag->setText(ev.at_pole ? "Inf" : QString::fromStdString(PRECISION.fmt(ev.magnitude)));
        val_gain->setText(ev.at_zero ? "Inf" : QString::fromStdString(PRECISION.fmt(ev.rl_gain_k)));

        QString stripe = on_rl ? Theme::BANNER_OK_BD : Theme::BANNER_WARN_BD;
        QString fg     = on_rl ? Theme::BANNER_OK_FG : Theme::BANNER_WARN_FG;

        rl_banner->setStyleSheet(QString(
            "QFrame { background-color: %1; border: none; border-left: 3px solid %2; border-radius: 0px; }"
        ).arg(Theme::BG_PANEL_ALT, stripe));
        banner_title->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border: none;").arg(fg));
        banner_right->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; font-size: 11px; border: none;").arg(Theme::TEXT_PRIMARY));
        banner_sub->setStyleSheet(QString("color: %1; font-size: 10px; border: none;").arg(Theme::TEXT_SECONDARY));

        for (auto* vl : {val_angle, val_mag, val_gain}) {
            vl->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 12px; font-weight: bold; border: none;").arg(Theme::TEXT_PRIMARY));
        }

        banner_title->setText(on_rl ? "ON ROOT LOCUS" : "OFF ROOT LOCUS");
        banner_right->setText(on_rl
            ? QString("|Δθ| = %1° (≤ %2°)").arg(QString::fromStdString(PRECISION.fmt(std::abs(def))), QString::number(tol))
            : QString("Δθ = %1°").arg(QString::fromStdString(PRECISION.fmt(def, true))));
        if (ev.at_pole && ev.at_zero) {
            banner_sub->setText("Exact open-loop pole-zero cancellation at s");
        } else if (ev.at_pole) {
            banner_sub->setText("Open-loop pole — Root Locus branch starting point (K = 0)");
        } else if (ev.at_zero) {
            banner_sub->setText("Open-loop zero — Root Locus branch endpoint (K → ∞)");
        } else if (on_rl) {
            QString est_tail;
            if (tp.real() < -1e-6) {
                double wn_tp = std::abs(tp);
                double z_tp  = std::clamp(-tp.real() / std::max(wn_tp, 1e-9), 0.0, 1.0);
                double ts_tp = 4.0 / (-tp.real());
                QString tp_s = (std::abs(tp.imag()) > 1e-5)
                    ? (QString::fromStdString(PRECISION.fmt(PI / std::abs(tp.imag()))) + "s")
                    : "∞";
                est_tail = QString("  |  2nd-Ord: ζ=%1 (%OS=%2%), Ts=%3s, Tp=%4")
                    .arg(QString::fromStdString(PRECISION.fmt(z_tp)))
                    .arg(QString::fromStdString(PRECISION.fmt(niseOsFromZeta(z_tp))))
                    .arg(QString::fromStdString(PRECISION.fmt(ts_tp)))
                    .arg(tp_s);
            }
            banner_sub->setText(QString("CL pole at s for %1 = %2%3")
                .arg(is_pole_sweep ? "a" : "K")
                .arg(QString::fromStdString(PRECISION.fmt(ev.rl_gain_k)))
                .arg(est_tail));
        } else {
            banner_sub->setText(QString("Off by %1° from ±180° (requires %2° compensator phase)")
                .arg(QString::fromStdString(PRECISION.fmt(std::abs(def))),
                     QString::fromStdString(PRECISION.fmt(def, true))));
        }

        canvas->poles = loop_poles;
        canvas->zeros = loop_zeros;
        canvas->loop_gain_factor = eval_gain;

        canvas->ghost_poles = model->uncompensatedLoopPolesS();
        canvas->ghost_zeros = model->uncompensatedLoopZerosS();
        canvas->show_ghost_locus = chk_ghost_rl && chk_ghost_rl->isChecked();

        canvas->comp_poles = model->comp_enabled_s ? model->c_poles : std::vector<Complex>{};
        canvas->comp_zeros = model->comp_enabled_s ? model->c_zeros : std::vector<Complex>{};

        canvas->test_point = tp;
        canvas->is_on_rl = on_rl;
        canvas->polar_display_mode = is_polar_mode;
        canvas->param_sym = is_pole_sweep ? "a" : "K";

        // Sync s-Plane Spec Overlay Lines
        canvas->show_ts_line   = chk_ts_spec->isChecked();
        canvas->spec_ts        = std::max(1e-4, parseNumericInput(edit_ts_spec->text().toStdString(), 2.0));
        canvas->show_tp_line   = chk_tp_spec->isChecked();
        canvas->spec_tp        = std::max(1e-4, parseNumericInput(edit_tp_spec->text().toStdString(), 1.0));
        canvas->show_zeta_line = chk_zeta_spec->isChecked();
        {
            QString z_raw = edit_zeta_spec->text().trimmed();
            double z_num = parseNumericInput(z_raw.toStdString(), 0.7071);
            if (z_raw.contains('%') || z_raw.contains("os", Qt::CaseInsensitive)) {
                canvas->spec_zeta = std::clamp(niseZetaFromOs(std::clamp(z_num, 0.0, 99.99)), 0.0, 1.0);
            } else {
                canvas->spec_zeta = std::clamp(z_num, 0.0, 1.0);
            }
        }

        // Compute Live Closed-Loop Poles & Zeros
        canvas->show_live_k_poles = chk_live_k->isChecked();
        canvas->live_k_val = std::max(0.0, parseNumericInput(edit_live_k->text().toStdString(), 1.0));
        live_k_poles_lbl->setVisible(canvas->show_live_k_poles);
        if (canvas->show_live_k_poles) {
            size_t deg = std::max(loop_poles.size(), loop_zeros.size());
            Poly den_p = polyFromRoots(loop_poles);
            Poly num_p = polyFromRoots(loop_zeros);
            Poly den_pad(deg + 1, Complex(0.0, 0.0));
            Poly num_pad(deg + 1, Complex(0.0, 0.0));
            for (size_t i = 0; i < den_p.size(); ++i) den_pad[deg + 1 - den_p.size() + i] = den_p[i];
            for (size_t i = 0; i < num_p.size(); ++i) num_pad[deg + 1 - num_p.size() + i] = num_p[i];

            double eff_k = canvas->live_k_val * eval_gain;
            Poly char_poly = polyAdd(den_pad, polyScale(num_pad, Complex(eff_k, 0.0)));
            canvas->live_cl_poles = solvePolynomialRoots(char_poly);

            std::vector<Complex> cl_z = model->zeros;
            if (model->comp_enabled_s) {
                cl_z.insert(cl_z.end(), model->c_zeros.begin(), model->c_zeros.end());
            }
            if (!model->unity_feedback_s) {
                cl_z.insert(cl_z.end(), model->h_poles.begin(), model->h_poles.end());
            }
            canvas->live_cl_zeros = cl_z;

            std::string p_list, z_list;
            for (size_t i = 0; i < canvas->live_cl_poles.size(); ++i) {
                p_list += (i ? ",  " : "") + PRECISION.fmtComplex(canvas->live_cl_poles[i]);
            }
            for (size_t i = 0; i < canvas->live_cl_zeros.size(); ++i) {
                z_list += (i ? ",  " : "") + PRECISION.fmtComplex(canvas->live_cl_zeros[i]);
            }
            QString param_sym = is_pole_sweep ? "a" : "K";
            live_k_poles_lbl->setText(QString("CL Poles @ %1=%2: [%3]  |  CL Zeros: [%4]")
                .arg(param_sym)
                .arg(QString::fromStdString(PRECISION.fmt(canvas->live_k_val)))
                .arg(p_list.empty() ? "None" : QString::fromStdString(p_list))
                .arg(z_list.empty() ? "None" : QString::fromStdString(z_list)));
        } else {
            canvas->live_cl_poles.clear();
            canvas->live_cl_zeros.clear();
            live_k_poles_lbl->clear();
        }

        // Sync Toggleable 2nd-Order Approximation Check
        bool want_2nd_check = chk_2nd_order && chk_2nd_order->isChecked();
        canvas->show_2nd_order_check = want_2nd_check && canvas->show_live_k_poles;
        if (second_order_lbl) {
            second_order_lbl->setVisible(want_2nd_check);
            if (want_2nd_check) {
                if (canvas->show_live_k_poles) {
                    canvas->second_order_report = analyzeSecondOrderApprox(canvas->live_cl_poles, canvas->live_cl_zeros);
                    const auto& rep = canvas->second_order_report;
                    QString bd = (rep.status == SecondOrderValidity::Valid)    ? Theme::BANNER_OK_BD
                               : (rep.status == SecondOrderValidity::Marginal) ? Theme::BANNER_WARN_BD
                                                                               : Theme::BANNER_ERR_BD;
                    QString fg = (rep.status == SecondOrderValidity::Valid)    ? Theme::BANNER_OK_FG
                               : (rep.status == SecondOrderValidity::Marginal) ? Theme::BANNER_WARN_FG
                                                                               : Theme::BANNER_ERR_FG;
                    second_order_lbl->setStyleSheet(QString(
                        "background-color: %1; color: %2; border: none; border-left: 3px solid %3; "
                        "border-radius: 0px; padding: 4px 8px; font-family: Monospace; font-size: 10px; font-weight: bold;")
                        .arg(Theme::BG_PANEL_ALT, fg, bd));
                    second_order_lbl->setText(rep.summary_text);
                } else {
                    canvas->second_order_report = {};
                    second_order_lbl->setStyleSheet(QString(
                        "background-color: %1; color: %2; border: none; border-left: 3px solid %3; "
                        "border-radius: 0px; padding: 4px 8px; font-family: Monospace; font-size: 10px;")
                        .arg(Theme::BG_PANEL_ALT, Theme::TEXT_SECONDARY, Theme::BORDER_INPUT));
                    second_order_lbl->setText("Check 'Vary Gain K' above to evaluate 2nd-order dominance and show the −5σd boundary.");
                }
            } else {
                canvas->second_order_report = {};
            }
        }

        canvas->repaint();
        if (notify) model->notify("root_locus");
    }
};