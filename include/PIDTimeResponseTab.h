#pragma once
#include "TimeResponseCanvas.h"
#include "DesignParametersDialog.h"
#include <QPointer>

// =============================================================================
// Tab 2: Time Response & Unified Controller Simulator View
// =============================================================================
class PIDTimeResponseTab : public QWidget {
    Q_OBJECT
public:
    SharedSystemModel* model;
    SimulationConfig cfg;

    QLineEdit *num_edit, *den_edit, *zeta_target_edit;
    PoleZeroEditorCard *poles_card, *zeros_card;
    UnifiedControllerCard* ctrl_card = nullptr;
    QComboBox *loop_mode_combo, *sig_combo;
    QLineEdit *mag_edit, *sine_w_edit, *gain_edit, *cursor_edit, *tmax_edit, *tol_edit;
    QLabel *sine_w_lbl = nullptr;
    QLabel *m_card1_title = nullptr, *m_card4_title = nullptr;
    QLabel *poly_status_lbl;

    QFrame* status_banner;
    QLabel *status_title_lbl, *status_right_lbl;
    QLabel *m_card1, *m_card2, *m_card3, *m_card4, *m_card5, *m_card6;
    TimeResponseCanvas* canvas;
    bool updating_ui = false;

    FeedbackConfigBar* fb_bar;
    MathFormulaWidget* tf_math_w;
    QCheckBox* chk_ol = nullptr;

    MathFormulaWidget* pid_design_formula_w;
    QPointer<DesignParametersDialog> design_dlg;

    std::map<std::string, bool> pid_lock_map = {
        {"kp", false}, {"kd", true}, {"ki", true}, {"os_pct", true},
        {"zeta", false}, {"wn", false}, {"ts", false}, {"tp", false},
        {"tr", false}, {"sigma_d", false}, {"omega_d", false}, {"ess", false}, {"rel_err_pct", false}
    };
    std::map<std::string, double> pid_input_map = {
        {"kp", 1.5}, {"kd", 0.0}, {"ki", 0.0}, {"os_pct", 20.0},
        {"zeta", 0.456}, {"wn", 5.48}, {"ts", 1.60}, {"tp", 0.64},
        {"tr", 0.34}, {"sigma_d", 2.50}, {"omega_d", 4.88}, {"ess", 0.20}, {"rel_err_pct", 20.0}
    };

    std::string formatScaledPlantNum() const {
        std::string monic_num = formatPolynomialFromRoots(model->zeros, "s");
        if (std::abs(model->plant_gain - 1.0) > 1e-9) {
            return model->zeros.empty()
                ? PRECISION.fmt(model->plant_gain)
                : (PRECISION.fmt(model->plant_gain) + " * (" + monic_num + ")");
        }
        return monic_num;
    }

    explicit PIDTimeResponseTab(SharedSystemModel* m, QWidget* parent = nullptr)
        : QWidget(parent), model(m)
    {
        auto* root_layout = new QHBoxLayout(this);
        root_layout->setContentsMargins(0, 0, 0, 0);
        auto* splitter = new QSplitter(Qt::Horizontal, this);
        splitter->setHandleWidth(2);
        root_layout->addWidget(splitter);

        auto* left_w = new QWidget();
        auto* left_v = new QVBoxLayout(left_w);
        left_v->setContentsMargins(0, 0, 0, 0);
        left_v->setSpacing(0);

        const QString combo_ss = QString(
            "QComboBox { background-color: %1; color: %2; border: 1px solid %3; border-radius: 2px; padding: 3px 6px; font-weight: bold; font-size: 11px; }"
            "QComboBox:hover { border-color: %4; }"
        ).arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY, Theme::BORDER_INPUT, Theme::BORDER_FOCUS);

        // 1. Plant G(s) Polynomial Solver Section
        auto* poly_card = makeCard();
        auto* poly_l = new QVBoxLayout(poly_card);
        poly_l->setContentsMargins(10, 8, 10, 8);
        poly_l->setSpacing(6);

        auto* poly_hdr = new QHBoxLayout();
        poly_hdr->setContentsMargins(0, 0, 0, 0);
        auto* solve_btn = makeActionBtn("Solve", Theme::TEXT_PRIMARY, Theme::BG_PANEL_ALT);
        solve_btn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        poly_hdr->addWidget(makeSectionHeader("Plant  G(s) = Num(s) / Den(s)"), 1);
        poly_hdr->addWidget(solve_btn);
        poly_l->addLayout(poly_hdr);

        auto* pgrid = new QGridLayout();
        pgrid->setContentsMargins(0, 0, 0, 0);
        pgrid->setHorizontalSpacing(6);
        pgrid->setVerticalSpacing(4);
        num_edit = makeDarkEntry();
        den_edit = makeDarkEntry();
        auto* nl = new QLabel("Num(s):");
        nl->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_SECONDARY));
        auto* dl = new QLabel("Den(s):");
        dl->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_SECONDARY));
        pgrid->addWidget(nl, 0, 0); pgrid->addWidget(num_edit, 0, 1);
        pgrid->addWidget(dl, 1, 0); pgrid->addWidget(den_edit, 1, 1);
        pgrid->setColumnStretch(1, 1);
        poly_l->addLayout(pgrid);

        poly_status_lbl = new QLabel("");
        poly_status_lbl->setWordWrap(true);
        poly_status_lbl->setVisible(false);
        poly_status_lbl->setStyleSheet(QString("color: %1; font-size: 10px; border: none;").arg(Theme::TEXT_MUTED));
        poly_l->addWidget(poly_status_lbl);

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

        fb_bar = new FeedbackConfigBar("s", "H");
        poly_l->addWidget(fb_bar);
        tf_math_w = new MathFormulaWidget("", QColor(Theme::ACCENT_ZERO), QColor(Theme::BG_INPUT), 10);
        poly_l->addWidget(tf_math_w);
        fb_bar->onChanged = [this]() {
            if (updating_ui) return;
            fb_bar->syncToModelS(model);
            runSimulation(true);
        };
        left_v->addWidget(poly_card);

        // 2. Unified Series Controller C(s) Card
        ctrl_card = new UnifiedControllerCard();
        left_v->addWidget(ctrl_card);

        // 3. Simulation, Quick Spec Target & Excitation Section
        auto* sim_card = makeCard();
        auto* pid_l = new QVBoxLayout(sim_card);
        pid_l->setContentsMargins(10, 8, 10, 8);
        pid_l->setSpacing(6);

        pid_l->addWidget(makeSectionHeader("Simulation & Excitation"));

        loop_mode_combo = new QComboBox();
        loop_mode_combo->addItems({
            "Closed-Loop System T(s)",
            "Open-Loop Plant G(s) Only"
        });
        loop_mode_combo->setStyleSheet(combo_ss);
        pid_l->addWidget(loop_mode_combo);

        auto* synth_bar = new FlowLayout(nullptr, 0, 6, 4);
        auto* l_zt = new QLabel("Target ζ / %OS:");
        l_zt->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
        zeta_target_edit = makeDarkEntry("0.456", 76);
        zeta_target_edit->setMinimumWidth(76);
        zeta_target_edit->setToolTip("Enter damping ratio ζ (0..1) OR percent overshoot ending with % (e.g. 15%)");
        auto* design_ctrl_btn = makeActionBtn("Quick Solve", Theme::TEXT_PRIMARY, Theme::BG_PANEL_ALT);
        auto* open_params_btn = makeActionBtn("Design Matrix...", Theme::TEXT_PRIMARY, Theme::BG_PANEL_ALT);
        synth_bar->addWidget(l_zt);
        synth_bar->addWidget(zeta_target_edit);
        synth_bar->addWidget(design_ctrl_btn);
        synth_bar->addWidget(open_params_btn);
        pid_l->addLayout(synth_bar);

        pid_design_formula_w = new MathFormulaWidget("", QColor(Theme::ACCENT_ZERO), QColor(Theme::BG_INPUT), 9, this);
        pid_design_formula_w->hide();

        // 2-Row Excitation Grid (stays clean and unclipped at 300px)
        auto* sim_grid = new QGridLayout();
        sim_grid->setContentsMargins(0, 2, 0, 0);
        sim_grid->setHorizontalSpacing(6);
        sim_grid->setVerticalSpacing(4);

        sig_combo = new QComboBox();
        sig_combo->addItems({"Step", "Impulse", "Ramp", "Sine"});
        sig_combo->setStyleSheet(combo_ss);
        mag_edit    = makeDarkEntry("1.0", 44);
        sine_w_edit = makeDarkEntry("2.0", 44);
        sine_w_edit->setToolTip("Sinusoidal input frequency ω in rad/s: r(t) = M·sin(ω·t)");
        gain_edit   = makeDarkEntry("1.0", 44);
        cursor_edit = makeDarkEntry("2.5", 44);
        tmax_edit   = makeDarkEntry("10.0", 44);
        tol_edit    = makeDarkEntry("2.0", 44);

        auto addCell = [&](int row_pair, int col, const QString& txt, QWidget* w, QLabel** out_lbl = nullptr) {
            auto* l = new QLabel(txt);
            l->setStyleSheet(QString("color: %1; font-size: 9px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
            if (out_lbl) *out_lbl = l;
            sim_grid->addWidget(l, row_pair * 2,     col);
            sim_grid->addWidget(w, row_pair * 2 + 1, col);
        };
        addCell(0, 0, "Input r(t)", sig_combo);
        addCell(0, 1, "Amp M",      mag_edit);
        addCell(0, 2, "Loop K",     gain_edit);
        addCell(0, 3, "ω (r/s)",    sine_w_edit, &sine_w_lbl);
        addCell(1, 0, "Cursor t",   cursor_edit);
        addCell(1, 1, "T_max (s)",  tmax_edit);
        addCell(1, 2, "Tol (±%)",   tol_edit);
        for (int c = 0; c < 3; ++c) sim_grid->setColumnStretch(c, 1);

        sine_w_lbl->setVisible(false);
        sine_w_edit->setVisible(false);
        pid_l->addLayout(sim_grid);
        left_v->addWidget(sim_card);

        // 4. Telemetry Section
        auto* tel_card = makeCard();
        auto* tel_l = new QVBoxLayout(tel_card);
        tel_l->setContentsMargins(10, 8, 10, 8);
        tel_l->setSpacing(6);

        tel_l->addWidget(makeSectionHeader("Telemetry"));

        status_banner = new QFrame();
        status_banner->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
        auto* sb_l = new FlowLayout(status_banner, 8, 10, 2);
        status_title_lbl = new QLabel("STABLE • Closed-Loop");
        status_right_lbl = new QLabel("max Re(s) = -2.00");
        sb_l->addWidget(status_title_lbl);
        sb_l->addWidget(status_right_lbl);
        tel_l->addWidget(status_banner);

        auto* mgrid = new QGridLayout();
        mgrid->setContentsMargins(0, 2, 0, 0);
        mgrid->setHorizontalSpacing(8);
        mgrid->setVerticalSpacing(6);

        auto makeTelCell = [&](int r, int c, const QString& title, QLabel*& val_lbl, QLabel** title_out = nullptr) {
            auto* b = new QFrame();
            b->setStyleSheet(QString("QFrame { background-color: %1; border: none; border-top: 1px solid %2; }")
                             .arg(Theme::BG_PANEL_ALT, Theme::BORDER_PANEL));
            auto* vl = new QVBoxLayout(b);
            vl->setContentsMargins(6, 5, 6, 5);
            vl->setSpacing(2);
            auto* tl = new QLabel(title);
            tl->setStyleSheet(QString("color: %1; font-size: 9px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
            tl->setWordWrap(true);
            if (title_out) *title_out = tl;
            val_lbl = new QLabel("—");
            val_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_PRIMARY));
            val_lbl->setWordWrap(true);
            vl->addWidget(tl);
            vl->addWidget(val_lbl);
            mgrid->addWidget(b, r, c);
        };
        makeTelCell(0, 0, "OVERSHOOT & S.S.E.",     m_card1, &m_card1_title);
        makeTelCell(0, 1, "RESPONSE TIMES",         m_card2);
        makeTelCell(1, 0, "DAMPING & FREQUENCIES",  m_card3);
        makeTelCell(1, 1, "STEADY-STATE & TYPE",    m_card4, &m_card4_title);
        makeTelCell(2, 0, "POLES (CL / OL)",        m_card5);
        makeTelCell(2, 1, "CURSOR @ t",             m_card6);
        mgrid->setColumnStretch(0, 1);
        mgrid->setColumnStretch(1, 1);
        tel_l->addLayout(mgrid);
        left_v->addWidget(tel_card);
        left_v->addStretch(1);

        // Right Plot Panel (Flush Canvas + Flat Header Strip)
        auto* right_w = new QWidget();
        right_w->setStyleSheet(QString("background-color: %1;").arg(Theme::BG_WINDOW));
        auto* right_l = new QVBoxLayout(right_w);
        right_l->setContentsMargins(0, 0, 0, 0);
        right_l->setSpacing(0);

        auto* plot_hdr = new QFrame();
        plot_hdr->setStyleSheet(QString("QFrame { background-color: %1; border: none; border-bottom: 1px solid %2; }")
                                .arg(Theme::BG_HEADER, Theme::BORDER_PANEL));
        auto* plot_hdr_l = new QHBoxLayout(plot_hdr);
        plot_hdr_l->setContentsMargins(12, 6, 12, 6);
        plot_hdr_l->setSpacing(10);

        auto* pt = new QLabel("TIME-DOMAIN RESPONSE  y(t)");
        pt->setToolTip("L-Click: Move Cursor t  |  Scroll / +/-: Zoom  |  R-Drag: Pan");
        pt->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; letter-spacing: 0.6px; border: none;").arg(Theme::TEXT_SECONDARY));

        auto makePlotChkStyle = [](const QString& active_col) {
            return QString(
                "QCheckBox { color: %1; font-weight: bold; font-size: 10px; border: none; }"
                "QCheckBox:checked { color: %2; }"
            ).arg(Theme::TEXT_PRIMARY, active_col);
        };

        chk_ol       = new QCheckBox("Open-Loop");     chk_ol->setStyleSheet(makePlotChkStyle(Theme::ACCENT_OPEN));
        auto* chk_u  = new QCheckBox("Control u(t)");  chk_u->setStyleSheet(makePlotChkStyle(Theme::ACCENT_POLE));
        auto* chk_in = new QCheckBox("s-Plane Inset"); chk_in->setChecked(true); chk_in->setStyleSheet(makePlotChkStyle(Theme::ACCENT_PID));
        auto* fit_b  = makeActionBtn("Fit View", Theme::TEXT_PRIMARY, Theme::BG_PANEL_ALT);
        fit_b->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);

        plot_hdr_l->addWidget(pt);
        plot_hdr_l->addStretch(1);
        plot_hdr_l->addWidget(chk_ol);
        plot_hdr_l->addWidget(chk_u);
        plot_hdr_l->addWidget(chk_in);
        plot_hdr_l->addWidget(fit_b);
        right_l->addWidget(plot_hdr);

        canvas = new TimeResponseCanvas(false);
        attachSvgExportMenu(canvas, "time_response.svg");
        attachCanvasZoomShortcuts(this, canvas);
        right_l->addWidget(canvas, 1);

        configureMainSplitter(splitter, wrapInLeftScroll(left_w, 300), right_w);

        // Connections
        connect(solve_btn, &QPushButton::clicked, this, &PIDTimeResponseTab::applyPolyNumDen);
        connect(num_edit, &QLineEdit::returnPressed, this, &PIDTimeResponseTab::applyPolyNumDen);
        connect(den_edit, &QLineEdit::returnPressed, this, &PIDTimeResponseTab::applyPolyNumDen);

        poles_card->onValuesChanged = [this]() {
            if (updating_ui) return;
            model->poles = poles_card->getValues();
            den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->poles, "s")));
            runSimulation(true);
        };
        zeros_card->onValuesChanged = [this]() {
            if (updating_ui) return;
            model->zeros = zeros_card->getValues();
            num_edit->setText(QString::fromStdString(formatScaledPlantNum()));
            runSimulation(true);
        };

        ctrl_card->onChanged = [this]() {
            if (updating_ui) return;
            if (model->isControllerEnabledS() && loop_mode_combo->currentIndex() == 1) {
                updating_ui = true;
                loop_mode_combo->setCurrentIndex(0);
                updating_ui = false;
            }
            runSimulation(true);
        };

        connect(loop_mode_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
            if (!updating_ui) runSimulation(true);
        });

        auto parseTargetOsPct = [this]() -> double {
            QString raw = zeta_target_edit->text().trimmed();
            double val = parseNumericInput(raw.toStdString(), 0.456);
            if (raw.contains('%') || raw.contains("os", Qt::CaseInsensitive)) {
                return std::clamp(val, 0.0, 99.99);
            }
            return niseOsFromZeta(std::clamp(val, 0.0, 1.0));
        };

        auto applyPidDesign = [this](const ConstraintMatrixAnalysis& ans) {
            pid_design_formula_w->setLatex(QString::fromStdString(ans.formulas_latex));
            model->setControllerEnabledS(true);
            model->ctrl_view_mode_s = 0;
            model->kp = ans.solved.at("kp");
            model->ki = ans.solved.at("ki");
            model->kd = ans.solved.at("kd");
            model->syncPidGainsToCompensator();

            updating_ui = true;
            loop_mode_combo->setCurrentIndex(0);
            bool pct_mode = zeta_target_edit->text().contains('%');
            zeta_target_edit->setText(pct_mode
                ? QString::fromStdString(PRECISION.fmt(ans.solved.at("os_pct")) + "%")
                : QString::fromStdString(PRECISION.fmt(ans.solved.at("zeta"))));
            ctrl_card->loadFromModelS(model);
            updating_ui = false;
            runSimulation(true);
        };

        connect(zeta_target_edit, &QLineEdit::editingFinished, this, [this, parseTargetOsPct]() {
            double os_v = parseTargetOsPct();
            pid_input_map["os_pct"] = os_v;
            pid_input_map["zeta"]   = niseZetaFromOs(os_v);
        });

        connect(design_ctrl_btn, &QPushButton::clicked, this, [this, applyPidDesign, parseTargetOsPct]() {
            pid_input_map["kp"] = model->kp;
            if (!pid_lock_map["kp"] && pid_lock_map["kd"] && pid_lock_map["ki"]) {
                pid_input_map["kd"] = 0.0;
                pid_input_map["ki"] = 0.0;
            } else {
                pid_input_map["kd"] = model->kd;
                pid_input_map["ki"] = model->ki;
            }
            pid_input_map["os_pct"] = parseTargetOsPct();
            auto ans = ParameterMatrixEngine::evaluate(pid_lock_map, pid_input_map, model);
            applyPidDesign(ans);
        });

        auto openSynthesizerModal = [this, applyPidDesign, parseTargetOsPct](int start_page) {
            if (design_dlg) {
                design_dlg->switchSubPage(start_page);
                design_dlg->raise();
                design_dlg->activateWindow();
                return;
            }
            pid_input_map["kp"] = model->kp;
            pid_input_map["kd"] = model->kd;
            pid_input_map["ki"] = model->ki;
            pid_input_map["os_pct"] = parseTargetOsPct();
            design_dlg = new DesignParametersDialog(
                model, &pid_lock_map, &pid_input_map, applyPidDesign,
                [this](double new_max_k) {
                    if (ctrl_card) ctrl_card->setMaxGainSlider(new_max_k);
                },
                this,
                [this](const RootLocusCompensatorResult& comp) {
                    model->setControllerEnabledS(true);
                    model->ctrl_view_mode_s = 1;
                    model->c_zeros = comp.comp_zeros;
                    model->c_poles = comp.comp_poles;
                    model->c_gain = comp.k_c;
                    model->c_num_str = formatPolynomialFromRoots(model->c_zeros, "s");
                    model->c_den_str = formatPolynomialFromRoots(model->c_poles, "s");
                    model->syncCompensatorToPidGains();
                    loadFromModel();
                    runSimulation(true);
                },
                [this]() {
                    model->setControllerEnabledS(false);
                    loadFromModel();
                    runSimulation(true);
                },
                [this]() {
                    loadFromModel();
                    runSimulation(true);
                }
            );
            design_dlg->setAttribute(Qt::WA_DeleteOnClose);
            design_dlg->switchSubPage(start_page);
            design_dlg->show();
        };

        connect(open_params_btn, &QPushButton::clicked, this, [openSynthesizerModal]() {
            openSynthesizerModal(1); // Page 1: Keep / Change Solver
        });
        ctrl_card->setSynthesizerCallback([openSynthesizerModal]() {
            openSynthesizerModal(2); // Page 2: Lead / Lag Compensator
        });

        for (auto* ed : {mag_edit, sine_w_edit, tmax_edit, gain_edit, tol_edit}) {
            connect(ed, &QLineEdit::editingFinished, this, [this]() { runSimulation(true); });
        }
        connect(cursor_edit, &QLineEdit::editingFinished, this, [this]() {
            updateCursorOnly(parseNumericInput(cursor_edit->text().toStdString(), 0.0));
        });
        connect(sig_combo, &QComboBox::currentTextChanged, this, [this](const QString& txt) {
            bool is_sine = (txt == "Sine");
            if (sine_w_lbl)  sine_w_lbl->setVisible(is_sine);
            if (sine_w_edit) sine_w_edit->setVisible(is_sine);
            runSimulation(true);
        });
        connect(chk_ol, &QCheckBox::toggled, this, [this](bool v) { canvas->show_ol = v; canvas->update(); });
        connect(chk_u,  &QCheckBox::toggled, this, [this](bool v) { canvas->show_u  = v; canvas->update(); });
        connect(chk_in, &QCheckBox::toggled, this, [this](bool v) { canvas->show_inset = v; canvas->update(); });
        connect(fit_b,  &QPushButton::clicked, this, [this]() { canvas->resetView(); });

        canvas->onCursorChanged = [this](double t_val) {
            updating_ui = true;
            cursor_edit->setText(QString::number(t_val, 'g', 6));
            updating_ui = false;
            updateCursorOnly(t_val);
        };

        loadFromModel();
    }

    void applyPolyNumDen() {
        try {
            auto pn = parsePolynomialInput(num_edit->text().toStdString());
            auto pd = parsePolynomialInput(den_edit->text().toStdString());
            if (std::abs(pd.leading_gain) <= 1e-14)
                throw std::runtime_error("Divide by zero: Den(s) cannot be 0.");
            if (std::abs(pn.leading_gain) <= 1e-14)
                throw std::runtime_error("Zero numerator: Num(s) cannot be 0.");
            model->zeros = pn.roots;
            model->poles = pd.roots;

            double ratio = pn.leading_gain / pd.leading_gain;
            if (std::abs(ratio) > 1e-12) model->plant_gain = ratio;

            if (model->zeros.size() > model->poles.size()) {
                poly_status_lbl->setVisible(true);
                poly_status_lbl->setStyleSheet("color: #f59e0b; font-size: 10px; font-weight: bold; border: none;");
                poly_status_lbl->setText(QString("Improper Plant G(s): deg(Num)=%1 > deg(Den)=%2")
                    .arg(model->zeros.size()).arg(model->poles.size()));
            } else {
                poly_status_lbl->setVisible(false);
            }

            poles_card->setValues(model->poles);
            zeros_card->setValues(model->zeros);
            if (fb_bar) fb_bar->syncToModelS(model);
            runSimulation(true);
        } catch (const std::exception& e) {
            poly_status_lbl->setVisible(true);
            poly_status_lbl->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::BANNER_ERR_FG));
            poly_status_lbl->setText(QString("Error: %1").arg(e.what()));
        }
    }

    void loadFromModel() {
        updating_ui = true;
        poles_card->setValues(model->poles);
        zeros_card->setValues(model->zeros);
        num_edit->setText(QString::fromStdString(formatScaledPlantNum()));
        den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->poles, "s")));
        mag_edit->setText(QString::number(model->input_magnitude, 'g', 4));
        sine_w_edit->setText(QString::number(model->sine_freq_rad, 'g', 5));
        if (ctrl_card) ctrl_card->loadFromModelS(model);
        if (fb_bar) fb_bar->loadFromModelS(model);
        updating_ui = false;
        runSimulation(false);
    }

    static QString fmtTelRows(const std::vector<QStringList>& rows) {
        const QString sep = QString(QChar(0x00A0)) + "| "; // Keeps '|' at end of line, wraps cleanly before next entry
        QStringList lines;
        for (const auto& row : rows) {
            QStringList glued;
            for (QString item : row) {
                item.replace(' ', QChar(0x00A0));
                glued << item;
            }
            lines << glued.join(sep);
        }
        return lines.join('\n');
    }

    void updateCursorOnly(double t_val) {
        if (!canvas->sim_res.has_value() || canvas->sim_res->t.empty()) {
            runSimulation(false);
            return;
        }
        auto& res = *canvas->sim_res;
        res.cursor_t = std::clamp(t_val, 0.0, res.t.back());
        cfg.cursor_time = res.cursor_t;

        auto it_hi = std::lower_bound(res.t.begin(), res.t.end(), res.cursor_t);
        if (it_hi == res.t.begin()) {
            res.cursor_y = res.y_primary.front();
            res.cursor_u = res.u_control.front();
            res.cursor_r = res.r.front();
        } else if (it_hi == res.t.end()) {
            res.cursor_y = res.y_primary.back();
            res.cursor_u = res.u_control.back();
            res.cursor_r = res.r.back();
        } else {
            size_t i1 = static_cast<size_t>(std::distance(res.t.begin(), it_hi));
            size_t i0 = i1 - 1;
            double dt_seg = res.t[i1] - res.t[i0];
            double alpha = (dt_seg > 1e-15) ? ((res.cursor_t - res.t[i0]) / dt_seg) : 0.0;
            res.cursor_y = res.y_primary[i0] + alpha * (res.y_primary[i1] - res.y_primary[i0]);
            res.cursor_u = res.u_control[i0] + alpha * (res.u_control[i1] - res.u_control[i0]);
            res.cursor_r = res.r[i0] + alpha * (res.r[i1] - res.r[i0]);
        }

        if (std::abs(res.cursor_t - res.peak_time) < 1e-9) {
            res.cursor_y = Complex(res.peak_value, 0.0);
        }

        double abs_mag = std::max(std::abs(cfg.input_magnitude), 1e-12);
        double tol_frac = std::max(cfg.settle_tol_pct, 0.05) / 100.0;
        res.cursor_abs_err = std::abs(res.cursor_r - res.cursor_y);
        res.cursor_rel_err_pct = (res.cursor_abs_err / abs_mag) * 100.0;
        res.cursor_within_tol = (std::abs(res.cursor_y - res.y_steady) / std::max(std::abs(res.y_steady), 1.0)) <= tol_frac;

        model->last_sim_result = res;

        m_card6->setText(fmtTelRows({
            {
                QString("y(%1s): %2").arg(QString::fromStdString(PRECISION.fmt(res.cursor_t)),
                                          QString::fromStdString(PRECISION.fmtComplex(res.cursor_y))),
                QString("e(t): %1 (%2%)").arg(QString::fromStdString(PRECISION.fmt(res.cursor_abs_err)),
                                              QString::fromStdString(PRECISION.fmt(res.cursor_rel_err_pct)))
            },
            {
                QString("u(%1s): %2").arg(QString::fromStdString(PRECISION.fmt(res.cursor_t)),
                                          QString::fromStdString(PRECISION.fmtComplex(res.cursor_u))),
                QString("r(t): %1").arg(QString::fromStdString(PRECISION.fmt(res.cursor_r)))
            }
        }));

        canvas->update();
    }

    void runSimulation(bool notify) {
        if (updating_ui) return;
        cfg.poles = model->poles;
        cfg.zeros = model->zeros;
        double k_mult = parseNumericInput(gain_edit->text().toStdString(), 1.0);
        cfg.plant_gain = model->plant_gain * k_mult;
        cfg.input_magnitude = parseNumericInput(mag_edit->text().toStdString(), 1.0);
        cfg.use_exact_comp_tf = model->isControllerEnabledS();

        bool is_improper = (cfg.zeros.size() > cfg.poles.size());
        if (is_improper) {
            poly_status_lbl->setVisible(true);
            poly_status_lbl->setStyleSheet("color: #f59e0b; font-size: 10px; font-weight: bold; border: none;");
            poly_status_lbl->setText(QString("Improper Plant G(s): deg(Num)=%1 > deg(Den)=%2")
                .arg(cfg.zeros.size()).arg(cfg.poles.size()));
        } else if (poly_status_lbl->text().startsWith("Improper")) {
            poly_status_lbl->setVisible(false);
        }

        cfg.unity_feedback = model->unity_feedback_s;
        cfg.h_poles = model->h_poles;
        cfg.h_zeros = model->h_zeros;
        cfg.h_gain  = model->h_gain;

        cfg.closed_loop = (loop_mode_combo->currentIndex() == 0);
        bool ctrl_on    = model->isControllerEnabledS();
        cfg.pid_enabled = ctrl_on;
        cfg.comp_enabled = ctrl_on;
        cfg.use_exact_comp_tf = ctrl_on && (model->ctrl_view_mode_s == 1 || model->isFinitePoleCompensatorS());
        cfg.c_poles = model->c_poles;
        cfg.c_zeros = model->c_zeros;
        cfg.c_gain  = model->c_gain;

        cfg.kp = model->kp;
        cfg.ki = model->ki;
        cfg.kd = model->kd;
        cfg.use_deriv_filter = model->pid_use_deriv_filter_s;
        cfg.deriv_filter_n   = model->deriv_filter_n;

        tf_math_w->setLatex(QString::fromStdString(fb_bar->formatActiveLatexS(model, cfg.closed_loop && ctrl_on)));

        cfg.signal_type = sig_combo->currentText().toStdString();
        cfg.sine_freq_rad = std::max(1e-4, std::abs(parseNumericInput(sine_w_edit->text().toStdString(), 2.0)));
        cfg.cursor_time = parseNumericInput(cursor_edit->text().toStdString(), 2.5);
        cfg.t_max = std::max(1e-6, parseNumericInput(tmax_edit->text().toStdString(), 10.0));
        cfg.settle_tol_pct = std::max(0.1, parseNumericInput(tol_edit->text().toStdString(), 2.0));

        SimulationResult res = ComplexTransferFunctionSimulator::evaluate(cfg);
        model->last_sim_result = res;

        if (notify) {
            model->input_magnitude = cfg.input_magnitude;
            model->sine_freq_rad   = cfg.sine_freq_rad;
            model->notify("pid_sim");
        }

        bool is_stable = (res.stability_state == "STABLE");
        bool banner_ok = is_stable && !is_improper;
        QString bd = banner_ok ? Theme::BANNER_OK_BD : Theme::BANNER_WARN_BD;
        QString fg = banner_ok ? Theme::BANNER_OK_FG : Theme::BANNER_WARN_FG;
        QString mode_tag = !cfg.closed_loop ? "Open-Loop" : (ctrl_on ? "CL (C(s) ON)" : "CL (C(s) = 1)");
        if (is_improper) {
            mode_tag += QString(" • IMPROPER G(s) (%1>%2)").arg(cfg.zeros.size()).arg(cfg.poles.size());
        }

        status_banner->setStyleSheet(QString(
            "QFrame { background-color: %1; border: none; border-left: 3px solid %2; }"
        ).arg(Theme::BG_PANEL_ALT, bd));
        status_title_lbl->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border: none;").arg(fg));
        status_right_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; font-size: 10px; border: none;").arg(Theme::TEXT_SECONDARY));

        status_title_lbl->setText(QString("%1 • %2 • %3")
            .arg(QString::fromStdString(res.stability_state))
            .arg(mode_tag)
            .arg(QString::fromStdString(res.damping_regime)));
        status_right_lbl->setText(QString("max Re(s) = %1").arg(QString::fromStdString(PRECISION.fmt(res.max_real_pole, true))));

        if (cfg.signal_type == "Sine" && res.has_sine_ss) {
            if (m_card1_title) m_card1_title->setText("SINE AMP & GAIN @ ω");
            m_card1->setText(fmtTelRows({
                {
                    QString("A_ss: %1 (Peak: %2)").arg(QString::fromStdString(PRECISION.fmt(res.sine_ss_amp)),
                                                       QString::fromStdString(PRECISION.fmt(res.peak_value))),
                    QString("ω: %1 r/s").arg(QString::fromStdString(PRECISION.fmt(cfg.sine_freq_rad)))
                },
                {
                    QString("|T(jω)|: %1 (%2 dB)").arg(QString::fromStdString(PRECISION.fmt(res.sine_ss_gain)),
                                                       QString::fromStdString(PRECISION.fmt(res.sine_ss_gain_db))),
                    QString("∠T: %1°").arg(QString::fromStdString(PRECISION.fmt(res.sine_ss_phase_deg, true)))
                }
            }));
        } else {
            if (m_card1_title) m_card1_title->setText("OVERSHOOT & S.S.E.");
            QString sse_str = (cfg.signal_type == "Step" && res.stability_state == "STABLE")
                ? QString::fromStdString(PRECISION.fmt(res.steady_state_error_signed))
                : "—";
            QString rel_str = (cfg.signal_type == "Step" && res.stability_state == "STABLE")
                ? (QString::fromStdString(PRECISION.fmt((res.steady_state_error_signed / std::max(std::abs(cfg.input_magnitude), 1e-12)) * 100.0)) + "%")
                : "—";
            m_card1->setText(fmtTelRows({
                {
                    QString("%OS: %1% (Nise: %2%)").arg(QString::fromStdString(PRECISION.fmt(res.overshoot_pct)),
                                                        QString::fromStdString(PRECISION.fmt(res.theo_os_pct))),
                    QString("Peak: %1").arg(QString::fromStdString(PRECISION.fmt(res.peak_value)))
                },
                {
                    QString("S.S.E.: %1").arg(sse_str),
                    QString("Rel. Err: %1").arg(rel_str)
                }
            }));
        }

        auto fmtSec = [](const std::optional<double>& v, const std::string& fallback = "—") -> QString {
            if (!v.has_value() || !std::isfinite(*v)) return QString::fromStdString(fallback);
            return QString::fromStdString(PRECISION.fmt(*v) + "s");
        };
        m_card2->setText(fmtTelRows({
            {
                QString("Tr: %1 (Nise: %2)").arg(fmtSec(res.rise_time), fmtSec(res.theo_tr_sec)),
                QString("Tp: %1s").arg(QString::fromStdString(PRECISION.fmt(res.peak_time)))
            },
            {
                QString("Ts(±2%): %1 (4/σd: %2)").arg(fmtSec(res.settling_time, ">Tmax"), fmtSec(res.theo_ts2_sec, "∞")),
                QString("Ts(±5%): %1").arg(fmtSec(res.settling_time_5pct, ">Tmax"))
            }
        }));

        m_card3->setText(fmtTelRows({
            {
                QString("ζ: %1 (OL: %2)").arg(QString::fromStdString(PRECISION.fmt(res.zeta)),
                                              QString::fromStdString(PRECISION.fmt(res.ol_zeta))),
                QString("ωn: %1 r/s").arg(QString::fromStdString(PRECISION.fmt(res.omega_n)))
            },
            {
                QString("ωd: %1 r/s").arg(QString::fromStdString(PRECISION.fmt(res.omega_d))),
                QString("σd: %1 s⁻¹ (τ=%2s)").arg(QString::fromStdString(PRECISION.fmt(res.sigma_d)),
                                                  QString::fromStdString(PRECISION.fmt(res.time_constant_tau)))
            }
        }));

        if (cfg.signal_type == "Sine" && res.has_sine_ss) {
            if (m_card4_title) m_card4_title->setText("SINUSOIDAL y_ss(t) & TYPE");
            m_card4->setText(fmtTelRows({
                {
                    QString("y_ss(t): %1·sin(%2t%3°)").arg(QString::fromStdString(PRECISION.fmt(res.sine_ss_amp)),
                                                           QString::fromStdString(PRECISION.fmt(cfg.sine_freq_rad)),
                                                           QString::fromStdString(PRECISION.fmt(res.sine_ss_phase_deg, true))),
                    QString("Type: %1").arg(res.system_type)
                },
                {
                    QString("Kp,pos: %1").arg(QString::fromStdString(PRECISION.fmt(res.kp_pos))),
                    QString("Kv: %1").arg(QString::fromStdString(PRECISION.fmt(res.kv_vel))),
                    QString("T(0): %1").arg(QString::fromStdString(PRECISION.fmt(res.dc_gain_cl)))
                }
            }));
        } else {
            if (m_card4_title) m_card4_title->setText("STEADY-STATE & TYPE");
            QString yss_str = (cfg.signal_type == "Step" && res.stability_state == "STABLE")
                ? QString::fromStdString(PRECISION.fmtComplex(res.y_steady))
                : (cfg.signal_type == "Impulse" && res.stability_state == "STABLE" ? "0" : "—");
            m_card4->setText(fmtTelRows({
                {
                    QString("y_ss: %1 (M=%2)").arg(yss_str, QString::fromStdString(PRECISION.fmt(cfg.input_magnitude))),
                    QString("Type: %1").arg(res.system_type)
                },
                {
                    QString("Kp,pos: %1").arg(QString::fromStdString(PRECISION.fmt(res.kp_pos))),
                    QString("Kv: %1").arg(QString::fromStdString(PRECISION.fmt(res.kv_vel))),
                    QString("T(0): %1").arg(QString::fromStdString(PRECISION.fmt(res.dc_gain_cl)))
                }
            }));
        }

        std::string cl_p_s, ol_p_s;
        for (size_t i = 0; i < std::min<size_t>(3, res.cl_poles.size()); ++i) cl_p_s += (i ? ", " : "") + PRECISION.fmtComplex(res.cl_poles[i]);
        for (size_t i = 0; i < std::min<size_t>(3, res.ol_poles.size()); ++i) ol_p_s += (i ? ", " : "") + PRECISION.fmtComplex(res.ol_poles[i]);
        m_card5->setText(QString("CL: [%1]\nOL: [%2]").arg(QString::fromStdString(cl_p_s), QString::fromStdString(ol_p_s)));

        m_card6->setText(fmtTelRows({
            {
                QString("y(%1s): %2").arg(QString::fromStdString(PRECISION.fmt(res.cursor_t)),
                                          QString::fromStdString(PRECISION.fmtComplex(res.cursor_y))),
                QString("e(t): %1 (%2%)").arg(QString::fromStdString(PRECISION.fmt(res.cursor_abs_err)),
                                              QString::fromStdString(PRECISION.fmt(res.cursor_rel_err_pct)))
            },
            {
                QString("u(%1s): %2").arg(QString::fromStdString(PRECISION.fmt(res.cursor_t)),
                                          QString::fromStdString(PRECISION.fmtComplex(res.cursor_u))),
                QString("r(t): %1").arg(QString::fromStdString(PRECISION.fmt(res.cursor_r)))
            }
        }));

        canvas->sim_res = res;
        canvas->show_cl = cfg.closed_loop;
        canvas->show_ol = (!cfg.closed_loop) || (chk_ol && chk_ol->isChecked());
        canvas->settle_tol_pct = cfg.settle_tol_pct;
        canvas->update();
    }
};