#pragma once
#include "TimeResponseCanvas.h"
#include "DesignParametersDialog.h"

// =============================================================================
// Tab 4: Discrete Time Response & Unified Digital Controller Simulator View
// =============================================================================
class DiscreteTimeResponseTab : public QWidget {
    Q_OBJECT
public:
    SharedSystemModel* model;
    DiscreteSimulationConfig cfg;

    QLineEdit *num_edit, *den_edit, *proto_zeta_edit, *proto_wn_edit, *ts_edit;
    PoleZeroEditorCard *poles_card, *zeros_card;
    UnifiedDiscreteControllerCard* ctrl_z_card = nullptr;
    QLineEdit *mag_edit, *kd_filt_edit, *cursor_edit, *nsamp_edit, *tol_edit;
    QComboBox *mode_combo, *sig_combo;
    QLabel *poly_status_lbl;

    QFrame* status_banner;
    QLabel *banner_title_lbl, *banner_right_lbl, *banner_sub_lbl;
    QLabel *m_card1, *m_card2, *m_card3, *m_card4;
    TimeResponseCanvas* canvas;
    bool updating_ui = false;

    FeedbackConfigBar* fb_bar;
    MathFormulaWidget* tf_math_w;

    explicit DiscreteTimeResponseTab(SharedSystemModel* m, QWidget* parent = nullptr)
        : QWidget(parent), model(m)
    {
        auto* root_layout = new QHBoxLayout(this);
        root_layout->setContentsMargins(0, 0, 0, 0);
        auto* splitter = new QSplitter(Qt::Horizontal, this);
        root_layout->addWidget(splitter);

        auto* left_w = new QWidget();
        auto* left_v = new QVBoxLayout(left_w);
        left_v->setContentsMargins(0, 0, 6, 0);
        left_v->setSpacing(6);

        // 1. Num(z) / Den(z) Card
        auto* poly_card = makeCard();
        auto* poly_l = new QVBoxLayout(poly_card);
        poly_l->setContentsMargins(10, 6, 10, 6);
        auto* phdr = new QHBoxLayout();
        auto* t1 = new QLabel("Plant / Filter  H(z) = Kd · Num(z) / Den(z)");
        t1->setStyleSheet(QString("color: %1; font-weight: bold; border:none;").arg(Theme::TEXT_PRIMARY));
        auto* solve_btn = makeActionBtn("Solve", Theme::ACCENT_ASYMP);
        solve_btn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        phdr->addWidget(t1, 1); phdr->addWidget(solve_btn);
        poly_l->addLayout(phdr);

        auto* pgrid = new QGridLayout();
        num_edit = makeDarkEntry();
        den_edit = makeDarkEntry();
        auto* nl = new QLabel("Num(z):"); nl->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; border:none;").arg(Theme::TEXT_SECONDARY));
        auto* dl = new QLabel("Den(z):"); dl->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; border:none;").arg(Theme::TEXT_SECONDARY));
        pgrid->addWidget(nl, 0, 0); pgrid->addWidget(num_edit, 0, 1);
        pgrid->addWidget(dl, 0, 2); pgrid->addWidget(den_edit, 0, 3);
        poly_l->addLayout(pgrid);

        poly_status_lbl = new QLabel("Enter Num(z) & Den(z) (e.g. z^2-0.94z+0.33) and press Enter.");
        poly_status_lbl->setWordWrap(true);
        poly_status_lbl->setStyleSheet(QString("color: %1; font-size: 10px; border:none;").arg(Theme::TEXT_MUTED));
        poly_l->addWidget(poly_status_lbl);

        auto* pz_row = new QHBoxLayout();
        poles_card = new PoleZeroEditorCard("H(z) z-Poles (×)", Theme::ACCENT_POLE, 0.6);
        zeros_card = new PoleZeroEditorCard("H(z) z-Zeros (○)", Theme::ACCENT_ZERO, -1.0);
        poles_card->peer_card = zeros_card;
        zeros_card->peer_card = poles_card;
        poles_card->syncHeightWithPeer();
        pz_row->addWidget(poles_card, 1);
        pz_row->addWidget(zeros_card, 1);
        poly_l->addLayout(pz_row);

        fb_bar = new FeedbackConfigBar("z", "H_fb");
        poly_l->addWidget(fb_bar);
        tf_math_w = new MathFormulaWidget("", QColor(Theme::ACCENT_ASYMP), QColor(Theme::BG_INPUT), 10);
        poly_l->addWidget(tf_math_w);
        fb_bar->onChanged = [this]() {
            if (updating_ui) return;
            fb_bar->syncToModelZ(model);
            runSimulation(true);
        };
        left_v->addWidget(poly_card);

        // 2. Unified Discrete Series Controller C(z) Card (Shared with Tab 3 & Tab 8)
        ctrl_z_card = new UnifiedDiscreteControllerCard();
        left_v->addWidget(ctrl_z_card);
        ctrl_z_card->onChanged = [this]() {
            if (updating_ui) return;
            if (model->isControllerEnabledZ() && mode_combo->currentIndex() == 0) {
                updating_ui = true;
                mode_combo->setCurrentIndex(1);
                updating_ui = false;
            }
            runSimulation(true);
        };

        // 3. Loop Topology, Prototype Mapping & Discrete Excitation Card
        auto* sim_card = makeCard();
        auto* pid_l = new QVBoxLayout(sim_card);
        pid_l->setContentsMargins(10, 6, 10, 6);
        pid_l->setSpacing(5);

        auto* mhdr = new QHBoxLayout();
        auto* t2 = new QLabel("Simulation & Excitation");
        t2->setStyleSheet(QString("color: %1; font-weight: bold; border:none;").arg(Theme::TEXT_PRIMARY));

        mode_combo = new QComboBox();
        mode_combo->addItems({
            "Open-Loop Filter H(z) Only",
            "Closed-Loop System T(z)"
        });
        mode_combo->setStyleSheet(QString("background-color: %1; color: %2; border: 1px solid %3; border-radius: 3px; padding: 3px 6px; font-weight: bold; font-size: 11px;")
                                  .arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY, Theme::BORDER_INPUT));
        mhdr->addWidget(t2);
        mhdr->addStretch(1);
        mhdr->addWidget(mode_combo);
        pid_l->addLayout(mhdr);

        // Prototype z = e^(s*Ts) & Norm H(1)=1 Bar
        auto* proto_bar = new FlowLayout(nullptr, 0, 6, 4);
        proto_zeta_edit = makeDarkEntry("0.707", 44);
        proto_wn_edit   = makeDarkEntry("15.0", 44);
        ts_edit         = makeDarkEntry(QString::number(model->ts), 44);
        auto* set_z_btn = makeActionBtn("Set z = e^(sTs)", Theme::ACCENT_ASYMP);
        auto* norm_btn  = makeActionBtn("Norm H(1)=1", Theme::ACCENT_ZERO);
        auto addP = [&](const QString& lbl, QWidget* w) {
            auto* l = new QLabel(lbl); l->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; font-weight: bold; border:none;").arg(Theme::TEXT_MUTED));
            proto_bar->addWidget(l); proto_bar->addWidget(w);
        };
        addP("ζ=", proto_zeta_edit);
        addP("ωn=", proto_wn_edit);
        addP("Ts=", ts_edit);
        proto_bar->addWidget(set_z_btn);
        proto_bar->addWidget(norm_btn);
        pid_l->addLayout(proto_bar);

        auto* ggrid = new QGridLayout();
        ggrid->setHorizontalSpacing(4);
        sig_combo = new QComboBox();
        sig_combo->addItems({"Step", "Impulse", "Ramp", "Sine", "Two-Tone"});
        sig_combo->setStyleSheet(mode_combo->styleSheet());
        mag_edit     = makeDarkEntry("1.0", 40);
        kd_filt_edit = makeDarkEntry("0.0955", 46);
        cursor_edit  = makeDarkEntry("15", 38);
        nsamp_edit   = makeDarkEntry("80", 38);
        tol_edit     = makeDarkEntry("2.0", 38);

        auto addC = [&](int c, const QString& lbl, QWidget* w) {
            auto* l = new QLabel(lbl); l->setStyleSheet(QString("color: %1; font-size: 9px; font-weight: bold; border:none;").arg(Theme::TEXT_MUTED));
            ggrid->addWidget(l, 0, c); ggrid->addWidget(w, 1, c);
        };
        addC(0, "Input r[k]", sig_combo);
        addC(1, "Amp M", mag_edit);
        addC(2, "Gain Kd", kd_filt_edit);
        addC(3, "Cursor k", cursor_edit);
        addC(4, "Samples N", nsamp_edit);
        addC(5, "Tol (±%)", tol_edit);
        pid_l->addLayout(ggrid);
        left_v->addWidget(sim_card);

        // 4. Discrete Evaluation & Stability Banner Card
        auto* tel_card = makeCard();
        auto* tel_l = new QVBoxLayout(tel_card);
        tel_l->setContentsMargins(10, 6, 10, 6);

        status_banner = new QFrame();
        status_banner->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        auto* sb_l = new QVBoxLayout(status_banner);
        sb_l->setContentsMargins(10, 5, 10, 5);
        sb_l->setSpacing(2);
        auto* sb_top = new QHBoxLayout();
        banner_title_lbl = new QLabel("DIGITAL FILTER BIBO STABLE");
        banner_right_lbl = new QLabel("max|z_p| = 0.7520");
        sb_top->addWidget(banner_title_lbl); sb_top->addStretch(); sb_top->addWidget(banner_right_lbl);
        banner_sub_lbl = new QLabel("y[k] = ...");
        banner_sub_lbl->setWordWrap(true);
        sb_l->addLayout(sb_top);
        sb_l->addWidget(banner_sub_lbl);
        tel_l->addWidget(status_banner);

        auto* mgrid = new QGridLayout();
        auto makeM = [&](int r, int c, const QString& t, QLabel*& out) {
            auto* b = makeCard();
            b->setStyleSheet(QString("background-color: %1; border: 1px solid %2; border-radius: 3px; padding: 4px;").arg(Theme::BG_INPUT, Theme::BORDER_INPUT));
            auto* vl = new QVBoxLayout(b);
            vl->setContentsMargins(6, 3, 6, 3);
            auto* tl = new QLabel(t); tl->setStyleSheet(QString("color: %1; font-size: 9px; font-weight: bold; border:none;").arg(Theme::TEXT_MUTED));
            out = new QLabel("—"); out->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; font-weight: bold; border:none;").arg(Theme::ACCENT_ZERO));
            tl->setWordWrap(true); out->setWordWrap(true);
            vl->addWidget(tl); vl->addWidget(out);
            mgrid->addWidget(b, r, c);
        };
        makeM(0, 0, "RISE / SETTLING SAMPLES", m_card1);
        makeM(0, 1, "OVERSHOOT / PEAK y[k] & S.S.E.", m_card2);
        makeM(1, 0, "EQUIV DAMPING ζ / ωn", m_card3);
        makeM(1, 1, "SAMPLE y[k] & |e_ss|", m_card4);
        tel_l->addLayout(mgrid);
        left_v->addWidget(tel_card, 1);

        // Right Plot Canvas
        auto* right_card = makeCard();
        auto* right_l = new QVBoxLayout(right_card);

        auto* plot_top_row = new QHBoxLayout();
        plot_top_row->setContentsMargins(0, 0, 0, 0);
        auto* rt = new QLabel("Discrete Time Sequence  y[k]");
        rt->setToolTip("L-Click: Sample k • Scroll / +/-: Zoom • R-Drag: Pan");
        rt->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 13px; border:none;").arg(Theme::TEXT_PRIMARY));
        auto* fit_b = makeActionBtn("Fit View", Theme::TEXT_PRIMARY, Theme::BG_PANEL);
        fit_b->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        plot_top_row->addWidget(rt);
        plot_top_row->addStretch();
        plot_top_row->addWidget(fit_b);
        right_l->addLayout(plot_top_row);

        auto* stems_chk = new QCheckBox("Stems");         stems_chk->setChecked(true); stems_chk->setStyleSheet(QString("color: %1; font-weight: bold;").arg(Theme::ACCENT_ZERO));
        auto* inset_chk = new QCheckBox("z-Plane Inset"); inset_chk->setChecked(true); inset_chk->setStyleSheet(QString("color: %1; font-weight: bold;").arg(Theme::ACCENT_ASYMP));
        auto* hint_l    = new QLabel("L-Click: Sample k  |  Scroll: Zoom  |  R-Drag: Pan");
        hint_l->setStyleSheet(QString("color: %1; font-size: 10px; border:none;").arg(Theme::TEXT_MUTED));

        auto* chk_flow = new FlowLayout(nullptr, 0, 10, 4);
        chk_flow->addWidget(stems_chk);
        chk_flow->addWidget(inset_chk);
        chk_flow->addWidget(hint_l);
        right_l->addLayout(chk_flow);

        canvas = new TimeResponseCanvas(true);
        attachSvgExportMenu(canvas, "discrete_time_response.svg");
        attachCanvasZoomShortcuts(this, canvas);
        right_l->addWidget(canvas, 1);

        configureMainSplitter(splitter, wrapInLeftScroll(left_w, 365), right_card);

        // Connections
        connect(solve_btn, &QPushButton::clicked, this, &DiscreteTimeResponseTab::applyPolyNumDen);
        connect(num_edit, &QLineEdit::returnPressed, this, &DiscreteTimeResponseTab::applyPolyNumDen);
        connect(den_edit, &QLineEdit::returnPressed, this, &DiscreteTimeResponseTab::applyPolyNumDen);

        poles_card->onValuesChanged = [this]() {
            if (updating_ui) return;
            model->z_poles = poles_card->getValues();
            den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->z_poles, "z")));
            runSimulation(true);
        };
        zeros_card->onValuesChanged = [this]() {
            if (updating_ui) return;
            model->z_zeros = zeros_card->getValues();
            num_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->z_zeros, "z")));
            runSimulation(true);
        };

        connect(set_z_btn, &QPushButton::clicked, this, [this]() {
            double zv = parseNumericInput(proto_zeta_edit->text().toStdString(), 0.7071);
            double wv = std::max(1e-4, parseNumericInput(proto_wn_edit->text().toStdString(), 15.0));
            double tsv = std::max(1e-5, parseNumericInput(ts_edit->text().toStdString(), 0.05));
            model->ts = tsv;
            model->z_poles = zPolesFromZetaWn(zv, wv, tsv);
            auto ev = evaluateTransferFunction(model->z_poles, model->z_zeros, Complex(1.0, 0.0), 1.0);
            if (ev.magnitude > 1e-9) model->filter_gain = 1.0 / ev.magnitude;
            if (!model->isCustomPoleZeroCompensatorZ()) model->syncDiscretePidToCompensator();
            loadFromModel();
            model->notify("discrete_sim");
        });

        connect(norm_btn, &QPushButton::clicked, this, [this]() {
            auto ev = evaluateTransferFunction(model->z_poles, model->z_zeros, Complex(1.0, 0.0), 1.0);
            if (ev.magnitude > 1e-9) {
                kd_filt_edit->setText(QString::number(1.0 / ev.magnitude, 'g', 5));
                runSimulation(true);
            }
        });

        connect(mode_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
            if (!updating_ui) runSimulation(true);
        });

        connect(ts_edit, &QLineEdit::editingFinished, this, [this]() {
            if (updating_ui) return;
            model->ts = std::max(1e-5, parseNumericInput(ts_edit->text().toStdString(), 0.05));
            if (!model->isCustomPoleZeroCompensatorZ()) {
                model->syncDiscretePidToCompensator();
                if (ctrl_z_card) ctrl_z_card->loadFromModelZ(model);
            }
            runSimulation(true);
        });

        for (auto* ed : {mag_edit, kd_filt_edit, cursor_edit, nsamp_edit, tol_edit}) {
            connect(ed, &QLineEdit::editingFinished, this, [this]() { runSimulation(true); });
        }
        connect(sig_combo, &QComboBox::currentTextChanged, this, [this]() { runSimulation(true); });
        connect(stems_chk, &QCheckBox::toggled, this, [this](bool v) { canvas->show_stems = v; canvas->update(); });
        connect(inset_chk, &QCheckBox::toggled, this, [this](bool v) { canvas->show_inset = v; canvas->update(); });
        connect(fit_b,     &QPushButton::clicked, this, [this]() { canvas->resetView(); });

        canvas->onCursorChanged = [this](double k_val) {
            cursor_edit->setText(QString::number(static_cast<int>(k_val)));
            runSimulation(false);
        };

        loadFromModel();
    }

    void applyPolyNumDen() {
        try {
            auto pn = parsePolynomialInput(num_edit->text().toStdString());
            auto pd = parsePolynomialInput(den_edit->text().toStdString());
            if (std::abs(pd.leading_gain) <= 1e-14)
                throw std::runtime_error("Divide by zero: Den(z) cannot be 0.");
            if (std::abs(pn.leading_gain) <= 1e-14)
                throw std::runtime_error("Zero numerator: Num(z) cannot be 0.");
            model->z_zeros = pn.roots;
            model->z_poles = pd.roots;
            double poly_ratio = pn.leading_gain / pd.leading_gain;
            if (std::abs(poly_ratio - 1.0) > 1e-9) {
                model->filter_gain *= poly_ratio;
                updating_ui = true;
                kd_filt_edit->setText(QString::number(model->filter_gain, 'g', 5));
                num_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->z_zeros, "z")));
                den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->z_poles, "z")));
                updating_ui = false;
            }
            poles_card->setValues(model->z_poles);
            zeros_card->setValues(model->z_zeros);
            if (fb_bar) fb_bar->syncToModelZ(model);
            runSimulation(true);
        } catch (const std::exception& e) {
            poly_status_lbl->setText(QString("Error: %1").arg(e.what()));
        }
    }

    void loadFromModel() {
        updating_ui = true;
        poles_card->setValues(model->z_poles);
        zeros_card->setValues(model->z_zeros);
        num_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->z_zeros, "z")));
        den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->z_poles, "z")));
        kd_filt_edit->setText(QString::number(model->filter_gain, 'g', 5));
        ts_edit->setText(QString::number(model->ts, 'g', 4));
        if (model->isControllerEnabledZ() && mode_combo->currentIndex() == 0) {
            mode_combo->setCurrentIndex(1);
        }
        if (ctrl_z_card) ctrl_z_card->loadFromModelZ(model);
        fb_bar->loadFromModelZ(model);
        updating_ui = false;
        runSimulation(false);
    }

    void runSimulation(bool notify) {
        if (updating_ui) return;
        cfg.z_poles = model->z_poles;
        cfg.z_zeros = model->z_zeros;
        cfg.filter_gain = parseNumericInput(kd_filt_edit->text().toStdString(), 0.0955);
        cfg.unity_feedback = model->unity_feedback_z;
        cfg.hz_fb_poles = model->hz_fb_poles;
        cfg.hz_fb_zeros = model->hz_fb_zeros;
        cfg.hz_fb_gain  = model->hz_fb_gain;

        cfg.input_magnitude = parseNumericInput(mag_edit->text().toStdString(), 1.0);
        cfg.ts = std::max(1e-5, parseNumericInput(ts_edit->text().toStdString(), 0.05));

        cfg.closed_loop = (mode_combo->currentIndex() == 1);
        bool ctrl_on    = model->isControllerEnabledZ();
        cfg.pid_enabled = ctrl_on;
        cfg.use_exact_comp_tf = ctrl_on;
        cfg.cz_poles = model->cz_poles;
        cfg.cz_zeros = model->cz_zeros;
        cfg.cz_gain  = model->cz_gain;

        cfg.kp = model->d_kp;
        cfg.ki = model->d_ki;
        cfg.kd = model->d_kd;
        cfg.disc_pid_method  = model->d_pid_method;
        cfg.use_deriv_filter = model->d_use_deriv_filter;
        cfg.deriv_filter_n   = model->d_deriv_filter_n;

        tf_math_w->setLatex(QString::fromStdString(fb_bar->formatActiveLatexZ(model, cfg.closed_loop && ctrl_on)));

        cfg.signal_type = sig_combo->currentText().toStdString();
        cfg.num_samples = std::max(10, static_cast<int>(parseNumericInput(nsamp_edit->text().toStdString(), 80)));
        cfg.cursor_k = std::clamp(static_cast<int>(parseNumericInput(cursor_edit->text().toStdString(), 15)), 0, cfg.num_samples - 1);
        cfg.settle_tol_pct = std::max(0.1, parseNumericInput(tol_edit->text().toStdString(), 2.0));

        auto res = DiscreteFilterSimulator::evaluate(cfg);
        model->last_discrete_result = res;

        if (notify) {
            model->filter_gain = cfg.filter_gain;
            model->ts = cfg.ts;
            model->notify("discrete_sim");
        }

        bool is_stable = (res.stability_state == "STABLE");
        QString bg = is_stable ? Theme::BANNER_OK_BG : Theme::BANNER_WARN_BG;
        QString bd = is_stable ? Theme::BANNER_OK_BD : Theme::BANNER_WARN_BD;
        QString fg = is_stable ? Theme::BANNER_OK_FG : Theme::BANNER_WARN_FG;
        QString sub_fg = is_stable ? "#a7f3d0" : "#fde68a";

        status_banner->setStyleSheet(QString("QFrame { background-color: %1; border: 1px solid %2; border-radius: 4px; }").arg(bg, bd));
        banner_title_lbl->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border: none;").arg(fg));
        banner_right_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; font-size: 11px; border: none;").arg(Theme::TEXT_PRIMARY));
        banner_sub_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; border: none;").arg(sub_fg));

        QString mode_tag = !cfg.closed_loop ? "Open-Loop H(z)" : (ctrl_on ? "CL (C(z) ON)" : "CL (C(z) = 1)");
        if (is_stable) {
            banner_title_lbl->setText(QString("BIBO STABLE • %1").arg(mode_tag));
        } else if (res.stability_state == "MARGINAL") {
            banner_title_lbl->setText(QString("MARGINAL (|z| = 1) • %1").arg(mode_tag));
        } else {
            banner_title_lbl->setText(QString("UNSTABLE (|z| > 1) • %1").arg(mode_tag));
        }
        banner_right_lbl->setText(QString("max|z_p| = %1").arg(QString::fromStdString(PRECISION.fmt(res.max_pole_mag))));
        banner_sub_lbl->setText(QString::fromStdString(res.diff_eq_str));

        QString kr_s = res.rise_samples.has_value()
            ? QString("%1 (%2s)").arg(res.rise_samples.value()).arg(QString::fromStdString(PRECISION.fmt(res.rise_time_sec)))
            : "N/A";
        QString ks_s = res.settling_samples.has_value()
            ? QString("%1 (%2s)").arg(res.settling_samples.value()).arg(QString::fromStdString(PRECISION.fmt(res.settling_time_sec)))
            : "> N";
        m_card1->setText(QString("kr: %1 | ks: %2").arg(kr_s, ks_s));

        double rel_err = (res.steady_state_error / std::max(std::abs(cfg.input_magnitude), 1e-12)) * 100.0;
        m_card2->setText(QString("%OS: %1% (pk %2) | S.S.E.: %3 (%4%)")
            .arg(QString::fromStdString(PRECISION.fmt(res.overshoot_pct)))
            .arg(QString::fromStdString(PRECISION.fmt(res.peak_value)))
            .arg(QString::fromStdString(PRECISION.fmt(res.steady_state_error)))
            .arg(QString::fromStdString(PRECISION.fmt(rel_err))));

        m_card3->setText(res.zeta.has_value()
            ? QString("ζ: %1 | ωn: %2 r/s").arg(QString::fromStdString(PRECISION.fmt(res.zeta)), QString::fromStdString(PRECISION.fmt(res.omega_n)))
            : "FIR / All-Zero");

        m_card4->setText(QString("y[%1] = %2 | S.S.E. = %3")
            .arg(res.cursor_k)
            .arg(QString::fromStdString(PRECISION.fmtComplex(res.cursor_y)))
            .arg(QString::fromStdString(PRECISION.fmt(res.steady_state_error))));

        canvas->dsim_res = res;
        canvas->show_cl = cfg.closed_loop;
        canvas->settle_tol_pct = cfg.settle_tol_pct;
        canvas->update();
    }
};