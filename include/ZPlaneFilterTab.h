#pragma once
#include "ComplexPlaneCanvas.h"
#include "DesignParametersDialog.h"

// =============================================================================
// Tab 3: z-Plane & Digital Filter Root Locus View (With Unified Controller C(z))
// =============================================================================
class ZPlaneFilterTab : public QWidget {
    Q_OBJECT
public:
    SharedSystemModel* model;
    std::function<void(double)> onSendToDiscreteSim;

    QLineEdit *num_edit, *den_edit, *cutoff_edit, *kd_edit, *ts_edit, *tp_v1_edit, *tp_v2_edit, *tol_edit;
    QLabel *tp_lbl1, *tp_lbl2, *poly_status_lbl;
    MathFormulaWidget* tf_math_w;
    PoleZeroEditorCard *poles_card, *zeros_card;
    UnifiedDiscreteControllerCard* comp_z_card = nullptr;
    QComboBox *preset_combo;
    QRadioButton *cart_radio, *polar_radio;
    QCheckBox* chk_tp_show = nullptr;
    QCheckBox* chk_ghost_rl = nullptr;
    bool is_polar_mode = false;
    double last_z_gain = 1.0;

    QFrame* rl_banner;
    QLabel *banner_title, *banner_right, *banner_sub;
    QLabel *val_angle, *val_mag, *val_gain, *val_zeta;
    ComplexPlaneCanvas* canvas;
    bool updating_ui = false;

    FeedbackConfigBar* fb_bar;

    ZPlaneFilterTab(SharedSystemModel* m, std::function<void(double)> send_cb, QWidget* parent = nullptr)
        : QWidget(parent), model(m), onSendToDiscreteSim(std::move(send_cb))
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

        // 1. Plant / Filter H(z) Polynomial & Pole-Zero Section
        auto* poly_card = makeCard();
        auto* poly_l = new QVBoxLayout(poly_card);
        poly_l->setContentsMargins(10, 8, 10, 8);
        poly_l->setSpacing(6);

        auto* poly_hdr = new QHBoxLayout();
        poly_hdr->setContentsMargins(0, 0, 0, 0);
        auto* solve_btn = makeActionBtn("Solve", Theme::TEXT_PRIMARY, Theme::BG_PANEL_ALT);
        solve_btn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        poly_hdr->addWidget(makeSectionHeader("Plant / Filter  H(z) = Kd · Num(z) / Den(z)"), 1);
        poly_hdr->addWidget(solve_btn);
        poly_l->addLayout(poly_hdr);

        auto* pgrid = new QGridLayout();
        pgrid->setContentsMargins(0, 0, 0, 0);
        pgrid->setHorizontalSpacing(6);
        pgrid->setVerticalSpacing(4);
        num_edit = makeDarkEntry();
        den_edit = makeDarkEntry();
        auto* nl = new QLabel("Num(z):");
        nl->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_SECONDARY));
        auto* dl = new QLabel("Den(z):");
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
        fb_bar->onChanged = [this]() {
            if (updating_ui) return;
            fb_bar->syncToModelZ(model);
            evaluateCurrent(true);
        };

        tf_math_w = new MathFormulaWidget("", QColor(Theme::ACCENT_ASYMP), QColor(Theme::BG_INPUT), 10);
        poly_l->addWidget(tf_math_w);
        left_v->addWidget(poly_card);

        // 2. Unified Discrete Series Controller C(z) Card
        comp_z_card = new UnifiedDiscreteControllerCard();
        left_v->addWidget(comp_z_card);
        comp_z_card->onChanged = [this]() {
            if (updating_ui) return;
            comp_z_card->syncToModelZ(model);
            if (model->isControllerEnabledZ() && chk_ghost_rl && !chk_ghost_rl->isChecked()) {
                updating_ui = true;
                chk_ghost_rl->setChecked(true);
                updating_ui = false;
            }
            evaluateCurrent(true);
        };

        // 3. Digital Filter Synthesizer Section
        auto* synth_card = makeCard();
        auto* synth_l = new QVBoxLayout(synth_card);
        synth_l->setContentsMargins(10, 8, 10, 8);
        synth_l->setSpacing(6);

        synth_l->addWidget(makeSectionHeader("Filter Synthesizer"));

        auto* shdr = new QHBoxLayout();
        shdr->setContentsMargins(0, 0, 0, 0);
        shdr->setSpacing(6);
        preset_combo = new QComboBox();
        preset_combo->setMinimumWidth(110);
        preset_combo->addItems({
            "Butterworth LPF (2nd)", "Butterworth HPF (2nd)", "Biquad Band-Pass",
            "Biquad Notch", "Moving Avg FIR (4-Tap)", "Tustin from s-Plane G(s)", "Matched z=e^(sTs) from G(s)"
        });
        preset_combo->setStyleSheet(combo_ss);
        auto* synth_btn = makeActionBtn("Synthesize", Theme::TEXT_PRIMARY, Theme::BG_PANEL_ALT);
        synth_btn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        shdr->addWidget(preset_combo, 1);
        shdr->addWidget(synth_btn);
        synth_l->addLayout(shdr);

        auto* sbot = new FlowLayout(nullptr, 0, 6, 4);
        cutoff_edit = makeDarkEntry("0.25", 48);
        kd_edit     = makeDarkEntry(QString::number(model->filter_gain), 52);
        ts_edit     = makeDarkEntry(QString::number(model->ts), 48);
        auto* snap_uc_btn = makeActionBtn("z = e^(jΩc)", Theme::TEXT_PRIMARY, Theme::BG_PANEL_ALT);
        auto addInline = [&](const QString& lbl, QWidget* w) {
            auto* l = new QLabel(lbl);
            l->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
            sbot->addWidget(l);
            sbot->addWidget(w);
        };
        addInline("Ωc/π:", cutoff_edit);
        addInline("Kd:", kd_edit);
        addInline("Ts (s):", ts_edit);
        sbot->addWidget(snap_uc_btn);
        synth_l->addLayout(sbot);
        left_v->addWidget(synth_card);

        // 4. Test Point z & Cartesian / Polar Switcher Section
        auto* tp_card = makeCard();
        auto* tp_l = new QVBoxLayout(tp_card);
        tp_l->setContentsMargins(10, 8, 10, 8);
        tp_l->setSpacing(5);

        auto* tp_hdr = new QHBoxLayout();
        tp_hdr->setContentsMargins(0, 0, 0, 0);
        cart_radio  = new QRadioButton("Cartesian"); cart_radio->setChecked(true);
        polar_radio = new QRadioButton("Polar");
        for (auto* rb : {cart_radio, polar_radio}) {
            rb->setStyleSheet(QString("QRadioButton { color: %1; font-weight: bold; font-size: 10px; border: none; }").arg(Theme::TEXT_SECONDARY));
        }
        tp_hdr->addWidget(makeSectionHeader("Test Point  z"));
        tp_hdr->addStretch();
        tp_hdr->addWidget(cart_radio);
        tp_hdr->addWidget(polar_radio);
        tp_l->addLayout(tp_hdr);

        auto* tp_grid = new QGridLayout();
        tp_grid->setContentsMargins(0, 0, 0, 0);
        tp_grid->setHorizontalSpacing(6);
        tp_grid->setVerticalSpacing(4);
        tp_lbl1 = new QLabel("Real Re(z)"); tp_lbl1->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
        tp_lbl2 = new QLabel("Imag Im(z)"); tp_lbl2->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
        auto* l_tl = new QLabel("Tol (±°)"); l_tl->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
        tp_v1_edit = makeDarkEntry(QString::number(model->z_test_point.real()));
        tp_v2_edit = makeDarkEntry(QString::number(model->z_test_point.imag()));
        tol_edit   = makeDarkEntry(QString::number(model->z_rl_tol_deg), 55);
        tp_grid->addWidget(tp_lbl1, 0, 0); tp_grid->addWidget(tp_v1_edit, 1, 0);
        tp_grid->addWidget(tp_lbl2, 0, 1); tp_grid->addWidget(tp_v2_edit, 1, 1);
        tp_grid->addWidget(l_tl,    0, 2); tp_grid->addWidget(tol_edit,   1, 2);
        tp_l->addLayout(tp_grid);
        left_v->addWidget(tp_card);

        // 5. z-Domain Evaluation & Difference Equation Section
        auto* res_card = makeCard();
        auto* res_l = new QVBoxLayout(res_card);
        res_l->setContentsMargins(10, 8, 10, 8);
        res_l->setSpacing(6);

        auto* res_hdr = new QHBoxLayout();
        res_hdr->setContentsMargins(0, 0, 0, 0);
        auto* send_btn = makeActionBtn("Send Gain to Sim", Theme::TEXT_PRIMARY, Theme::BG_PANEL_ALT);
        send_btn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        res_hdr->addWidget(makeSectionHeader("z-Domain Evaluation"));
        res_hdr->addStretch();
        res_hdr->addWidget(send_btn);
        res_l->addLayout(res_hdr);

        rl_banner = new QFrame();
        rl_banner->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
        auto* bl = new QVBoxLayout(rl_banner);
        bl->setContentsMargins(10, 6, 10, 6);
        bl->setSpacing(3);

        auto* btop = new FlowLayout(nullptr, 0, 8, 2);
        banner_title = new QLabel("BIBO STABLE • ON z-LOCUS");
        banner_right = new QLabel("max|z_p| = 0.7500");
        btop->addWidget(banner_title);
        btop->addWidget(banner_right);

        banner_sub = new QLabel("y[k] = ...");
        banner_sub->setWordWrap(true);
        banner_sub->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
        bl->addLayout(btop);
        bl->addWidget(banner_sub);
        res_l->addWidget(rl_banner);

        auto* mgrid = new QGridLayout();
        mgrid->setContentsMargins(0, 2, 0, 0);
        mgrid->setHorizontalSpacing(8);
        mgrid->setVerticalSpacing(6);
        auto makeM = [&](int r, int c, const QString& t, QLabel*& out) {
            auto* b = new QFrame();
            b->setStyleSheet(QString("QFrame { background-color: %1; border: none; border-top: 1px solid %2; }")
                             .arg(Theme::BG_PANEL_ALT, Theme::BORDER_PANEL));
            auto* vl = new QVBoxLayout(b);
            vl->setContentsMargins(6, 5, 6, 5);
            vl->setSpacing(2);
            auto* tl = new QLabel(t);
            tl->setStyleSheet(QString("color: %1; font-size: 9px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
            tl->setWordWrap(true);
            out = new QLabel("—");
            out->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 11px; font-weight: bold; border: none;").arg(Theme::TEXT_PRIMARY));
            out->setWordWrap(true);
            vl->addWidget(tl);
            vl->addWidget(out);
            mgrid->addWidget(b, r, c);
        };
        makeM(0, 0, "NET ANGLE ∠L(z)",      val_angle);
        makeM(0, 1, "MAG |L(z)| & dB",      val_mag);
        makeM(1, 0, "RL GAIN K = 1/|L(z)|", val_gain);
        makeM(1, 1, "EQUIV DAMPING ζ / ωn", val_zeta);
        mgrid->setColumnStretch(0, 1);
        mgrid->setColumnStretch(1, 1);
        res_l->addLayout(mgrid);
        left_v->addWidget(res_card);
        left_v->addStretch(1);

        // Right z-Plane Canvas (Flush Header Strip + Full-Bleed Canvas)
        auto* right_pane = new QWidget();
        auto* right_l = new QVBoxLayout(right_pane);
        right_l->setContentsMargins(0, 0, 0, 0);
        right_l->setSpacing(0);

        auto* plot_hdr_bar = new PlotHeaderBar("COMPLEX z-PLANE & UNIT CIRCLE");
        auto* toggle_panel_btn = plot_hdr_bar->toggle_btn;
        auto* fit_b            = plot_hdr_bar->fit_btn;

        chk_ghost_rl  = new QCheckBox("Ghost RL");          chk_ghost_rl->setChecked(false); chk_ghost_rl->setStyleSheet(PlotHeaderBar::checkboxStyle(Theme::TEXT_SECONDARY));
        auto* chk_uc  = new QCheckBox("Unit Circle |z|=1"); chk_uc->setChecked(true);  chk_uc->setStyleSheet(PlotHeaderBar::checkboxStyle(Theme::ACCENT_ASYMP));
        auto* chk_zg  = new QCheckBox("ζ/ωn Grid");         chk_zg->setChecked(true);  chk_zg->setStyleSheet(PlotHeaderBar::checkboxStyle(Theme::ACCENT_PID));
        auto* chk_rl  = new QCheckBox("Root Locus");        chk_rl->setChecked(true);  chk_rl->setStyleSheet(PlotHeaderBar::checkboxStyle(Theme::ACCENT_LOCUS));
        auto* chk_dep = new QCheckBox("Dep/Arr ∠");         chk_dep->setChecked(true); chk_dep->setStyleSheet(PlotHeaderBar::checkboxStyle(Theme::ACCENT_IMAG));
        chk_tp_show   = new QCheckBox("Test Point");        chk_tp_show->setChecked(true); chk_tp_show->setStyleSheet(PlotHeaderBar::checkboxStyle(Theme::ACCENT_ARROW));

        for (QCheckBox* w : {chk_ghost_rl, chk_uc, chk_zg, chk_rl, chk_dep, chk_tp_show}) {
            plot_hdr_bar->addControl(w);
        }
        right_l->addWidget(plot_hdr_bar);

        canvas = new ComplexPlaneCanvas(true);
        attachSvgExportMenu(canvas, "z_plane_root_locus.svg");
        attachCanvasZoomShortcuts(this, canvas);
        right_l->addWidget(canvas, 1);

        auto* left_scroll = wrapInLeftScroll(left_w, 300);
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
        connect(solve_btn, &QPushButton::clicked, this, &ZPlaneFilterTab::applyPolyNumDen);
        connect(num_edit, &QLineEdit::returnPressed, this, &ZPlaneFilterTab::applyPolyNumDen);
        connect(den_edit, &QLineEdit::returnPressed, this, &ZPlaneFilterTab::applyPolyNumDen);

        poles_card->onValuesChanged = [this]() {
            if (updating_ui) return;
            model->z_poles = poles_card->getValues();
            den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->z_poles, "z")));
            evaluateCurrent(true);
        };
        zeros_card->onValuesChanged = [this]() {
            if (updating_ui) return;
            model->z_zeros = zeros_card->getValues();
            num_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->z_zeros, "z")));
            evaluateCurrent(true);
        };

        connect(synth_btn, &QPushButton::clicked, this, [this]() {
            static const std::vector<std::string> keys = {
                "butter_lp", "butter_hp", "biquad_bp", "biquad_notch", "fir_ma4", "tustin_from_s", "matched_from_s"
            };
            int idx = std::clamp(preset_combo->currentIndex(), 0, static_cast<int>(keys.size()) - 1);
            double wc = parseNumericInput(cutoff_edit->text().toStdString(), 0.25);
            double ts = std::max(1e-5, parseNumericInput(ts_edit->text().toStdString(), 0.05));
            std::tie(model->z_poles, model->z_zeros, model->filter_gain) =
                DiscreteFilterSimulator::designFilterPreset(keys[idx], wc, ts, model->poles, model->zeros, model->plant_gain);
            model->ts = ts;
            if (model->isControllerEnabledZ() && !model->isCustomPoleZeroCompensatorZ()) {
                model->syncDiscretePidToCompensator();
            }
            if (!model->z_poles.empty()) model->z_test_point = model->z_poles[0];
            loadFromModel();
            model->notify("z_plane");
        });

        connect(snap_uc_btn, &QPushButton::clicked, this, [this]() {
            double wc = parseNumericInput(cutoff_edit->text().toStdString(), 0.25);
            Complex z_uc = std::polar(1.0, PI * wc);
            updating_ui = true;
            if (!is_polar_mode) {
                tp_v1_edit->setText(QString::number(z_uc.real(), 'g', 4));
                tp_v2_edit->setText(QString::number(z_uc.imag(), 'g', 4));
            } else {
                tp_v1_edit->setText("1");
                tp_v2_edit->setText(QString::number(180.0 * wc, 'g', 4));
            }
            updating_ui = false;
            evaluateCurrent(true);
        });

        connect(cart_radio, &QRadioButton::toggled, this, [this](bool checked) {
            if (!updating_ui) onCoordModeSwitch(!checked);
        });

        connect(ts_edit, &QLineEdit::editingFinished, this, [this]() {
            if (updating_ui) return;
            model->ts = std::max(1e-5, parseNumericInput(ts_edit->text().toStdString(), 0.05));
            if (!model->isCustomPoleZeroCompensatorZ()) {
                model->syncDiscretePidToCompensator();
                if (comp_z_card) comp_z_card->loadFromModelZ(model);
            }
            evaluateCurrent(true);
        });

        for (auto* ed : {kd_edit, tp_v1_edit, tp_v2_edit, tol_edit}) {
            connect(ed, &QLineEdit::textEdited, this, [this]() { if (!updating_ui) evaluateCurrent(true); });
        }
        connect(chk_ghost_rl, &QCheckBox::toggled, this, [this](bool v) {
            canvas->show_ghost_locus = v;
            canvas->ghost_poles = model->uncompensatedLoopPolesZ();
            canvas->ghost_zeros = model->uncompensatedLoopZerosZ();
            canvas->update();
        });
        connect(chk_uc,  &QCheckBox::toggled, this, [this](bool v) { canvas->show_unit_circle = v; canvas->update(); });
        connect(chk_zg,  &QCheckBox::toggled, this, [this](bool v) { canvas->show_zgrid = v; canvas->update(); });
        connect(chk_rl,  &QCheckBox::toggled, this, [this](bool v) { canvas->show_locus = v; canvas->update(); });
        connect(chk_dep, &QCheckBox::toggled, this, [this](bool v) { canvas->show_dep_arr_angles = v; canvas->update(); });
        connect(chk_tp_show, &QCheckBox::toggled, this, [this, tp_card, res_card](bool v) {
            canvas->show_test_point = v;
            tp_card->setEnabled(v);
            res_card->setEnabled(v);
            canvas->update();
        });
        connect(fit_b, &QPushButton::clicked, this, [this]() { canvas->resetView(); });
        connect(send_btn, &QPushButton::clicked, this, [this]() {
            if (!std::isfinite(last_z_gain) || last_z_gain < 0.0) return;
            model->applyZRootLocusLoopGain(last_z_gain);
            if (comp_z_card) comp_z_card->loadFromModelZ(model);
            if (onSendToDiscreteSim) onSendToDiscreteSim(last_z_gain);
        });

        canvas->onPointSelected = [this](Complex zt) {
            if (chk_tp_show && !chk_tp_show->isChecked()) return;
            updating_ui = true;
            if (!is_polar_mode) {
                tp_v1_edit->setText(QString::number(zt.real(), 'g', 5));
                tp_v2_edit->setText(QString::number(zt.imag(), 'g', 5));
            } else {
                tp_v1_edit->setText(QString::number(std::abs(zt), 'g', 5));
                tp_v2_edit->setText(QString::number(std::arg(zt) * 180.0 / PI, 'g', 5));
            }
            updating_ui = false;
            evaluateCurrent(false);
        };

        loadFromModel();
    }

    void onCoordModeSwitch(bool to_polar) {
        if (to_polar == is_polar_mode) return;
        double v1 = parseNumericInput(tp_v1_edit->text().toStdString(), 0.0);
        double v2 = parseNumericInput(tp_v2_edit->text().toStdString(), 0.0);
        updating_ui = true;
        if (to_polar) {
            Complex z(v1, v2);
            tp_lbl1->setText("Magnitude |z|");
            tp_lbl2->setText("Angle (deg)");
            tp_v1_edit->setText(QString::number(std::abs(z), 'g', 5));
            tp_v2_edit->setText(QString::number(std::arg(z) * 180.0 / PI, 'g', 5));
        } else {
            Complex z = std::polar(v1, v2 * PI / 180.0);
            tp_lbl1->setText("Real Re(z)");
            tp_lbl2->setText("Imag Im(z)");
            tp_v1_edit->setText(QString::number(z.real(), 'g', 5));
            tp_v2_edit->setText(QString::number(z.imag(), 'g', 5));
        }
        is_polar_mode = to_polar;
        updating_ui = false;
        evaluateCurrent(true);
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
                kd_edit->setText(QString::number(model->filter_gain, 'g', 5));
                num_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->z_zeros, "z")));
                den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->z_poles, "z")));
                updating_ui = false;
            }

            if (model->z_zeros.size() > model->z_poles.size()) {
                poly_status_lbl->setVisible(true);
                poly_status_lbl->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::BANNER_WARN_FG));
                poly_status_lbl->setText(QString("Improper / Non-Causal H(z): deg(Num)=%1 > deg(Den)=%2")
                    .arg(model->z_zeros.size()).arg(model->z_poles.size()));
            } else {
                poly_status_lbl->clear();
                poly_status_lbl->setVisible(false);
            }

            poles_card->setValues(model->z_poles);
            zeros_card->setValues(model->z_zeros);
            if (fb_bar) fb_bar->syncToModelZ(model);
            evaluateCurrent(true);
        } catch (const std::exception& e) {
            poly_status_lbl->setVisible(true);
            poly_status_lbl->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::BANNER_ERR_FG));
            poly_status_lbl->setText(QString("Polynomial error: %1").arg(e.what()));
        }
    }

    void loadFromModel() {
        updating_ui = true;
        poles_card->setValues(model->z_poles);
        zeros_card->setValues(model->z_zeros);
        num_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->z_zeros, "z")));
        den_edit->setText(QString::fromStdString(formatPolynomialFromRoots(model->z_poles, "z")));
        kd_edit->setText(QString::number(model->filter_gain, 'g', 5));
        ts_edit->setText(QString::number(model->ts, 'g', 4));
        if (!is_polar_mode) {
            tp_v1_edit->setText(QString::number(model->z_test_point.real(), 'g', 4));
            tp_v2_edit->setText(QString::number(model->z_test_point.imag(), 'g', 4));
        } else {
            tp_v1_edit->setText(QString::number(std::abs(model->z_test_point), 'g', 4));
            tp_v2_edit->setText(QString::number(std::arg(model->z_test_point) * 180.0 / PI, 'g', 4));
        }
        tol_edit->setText(QString::number(model->z_rl_tol_deg, 'g', 3));
        fb_bar->loadFromModelZ(model);
        if (comp_z_card) comp_z_card->loadFromModelZ(model);
        if (chk_ghost_rl && model->isControllerEnabledZ()) chk_ghost_rl->setChecked(true);
        updating_ui = false;
        evaluateCurrent(false);
    }

    void evaluateCurrent(bool notify) {
        model->filter_gain = parseNumericInput(kd_edit->text().toStdString(), 1.0);
        model->ts = std::max(1e-5, parseNumericInput(ts_edit->text().toStdString(), 0.05));
        double v1 = parseNumericInput(tp_v1_edit->text().toStdString(), 0.68);
        double v2 = parseNumericInput(tp_v2_edit->text().toStdString(), 0.32);
        Complex zt = is_polar_mode ? std::polar(v1, v2 * PI / 180.0) : Complex(v1, v2);
        double tol = std::abs(parseNumericInput(tol_edit->text().toStdString(), 0.5));
        model->z_test_point = zt;
        model->z_rl_tol_deg = tol;

        auto loop_z_poles = model->effectiveLoopPolesZ();
        auto loop_z_zeros = model->effectiveLoopZerosZ();
        double base_z_gain = model->uncompensatedLoopGainZ();
        if (std::abs(base_z_gain) < 1e-15) base_z_gain = 1.0;

        if (model->z_zeros.size() > model->z_poles.size()) {
            poly_status_lbl->setVisible(true);
            poly_status_lbl->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::BANNER_WARN_FG));
            poly_status_lbl->setText(QString("Improper / Non-Causal H(z): deg(Num)=%1 > deg(Den)=%2")
                .arg(model->z_zeros.size()).arg(model->z_poles.size()));
        } else if (!poly_status_lbl->text().startsWith("Polynomial error:")) {
            poly_status_lbl->clear();
            poly_status_lbl->setVisible(false);
        }

        tf_math_w->setLatex(QString::fromStdString(fb_bar->formatActiveLatexZ(model, true)));

        Poly nz = polyScale(polyFromRoots(model->z_zeros), Complex(model->filter_gain, 0.0));
        Poly dz = polyFromRoots(model->z_poles);
        auto [b, a] = DiscreteFilterSimulator::toCausalBA(nz, dz);
        std::string diff_str = DiscreteFilterSimulator::formatDifferenceEquation(b, a);

        double max_p_mag = 0.0;
        for (const auto& p : model->z_poles) max_p_mag = std::max(max_p_mag, std::abs(p));
        bool bibo_ok = max_p_mag < 1.0 - 1e-5;
        QString bibo_tag = bibo_ok ? "H(z) BIBO STABLE" : (max_p_mag <= 1.0 + 1e-5 ? "H(z) MARGINAL |z|=1" : "H(z) UNSTABLE |z|>1");

        auto ev = evaluateTransferFunction(loop_z_poles, loop_z_zeros, zt, base_z_gain);
        last_z_gain = ev.rl_gain_k;
        double def = computeAngleDeficiency(ev.angle_deg);
        bool on_rl = ev.at_pole || ev.at_zero || (std::abs(def) <= tol);

        double db_val = (ev.magnitude > 1e-12 && std::isfinite(ev.magnitude)) ? (20.0 * std::log10(ev.magnitude)) : -999.0;
        val_angle->setText((ev.at_pole || ev.at_zero) ? "Undefined" : QString::fromStdString(PRECISION.fmt(ev.angle_deg) + "°"));
        val_mag->setText(ev.at_pole ? "Inf (+∞ dB)" : QString("%1 (%2 dB)")
            .arg(QString::fromStdString(PRECISION.fmt(ev.magnitude)))
            .arg(QString::fromStdString(PRECISION.fmt(db_val, true))));
        val_gain->setText(ev.at_zero ? "Inf" : QString::fromStdString(PRECISION.fmt(ev.rl_gain_k)));

        auto zm = computeDominantZMetrics(loop_z_poles, model->ts);
        if (zm.zeta.has_value() && zm.omega_n.has_value()) {
            val_zeta->setText(QString("ζ=%1 | ωn=%2 r/s")
                .arg(QString::fromStdString(PRECISION.fmt(zm.zeta)))
                .arg(QString::fromStdString(PRECISION.fmt(zm.omega_n))));
        } else {
            val_zeta->setText("FIR (All-Zero)");
        }

        bool all_ok = bibo_ok && on_rl;
        QString bd = all_ok ? Theme::BANNER_OK_BD : (bibo_ok ? Theme::BANNER_WARN_BD : Theme::BANNER_ERR_BD);
        QString fg = all_ok ? Theme::BANNER_OK_FG : (bibo_ok ? Theme::BANNER_WARN_FG : Theme::BANNER_ERR_FG);

        rl_banner->setStyleSheet(QString(
            "QFrame { background-color: %1; border: none; border-left: 3px solid %2; border-radius: 0px; }"
        ).arg(Theme::BG_PANEL_ALT, bd));
        banner_title->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border: none;").arg(fg));
        banner_right->setStyleSheet(QString("color: %1; font-family: Monospace; font-weight: bold; font-size: 10px; border: none;").arg(Theme::TEXT_SECONDARY));
        banner_sub->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; border: none;").arg(Theme::TEXT_SECONDARY));

        QString rl_tag = on_rl ? "ON z-LOCUS" : QString("OFF z-LOCUS (Δθ=%1°)").arg(QString::fromStdString(PRECISION.fmt(def, true)));
        banner_title->setText(QString("%1  •  %2").arg(bibo_tag, rl_tag));
        banner_right->setText(QString("max|z_p| = %1").arg(QString::fromStdString(PRECISION.fmt(max_p_mag))));
        banner_sub->setText(QString::fromStdString(diff_str));

        canvas->poles = loop_z_poles;
        canvas->zeros = loop_z_zeros;
        canvas->loop_gain_factor = base_z_gain;
        canvas->ghost_poles = model->uncompensatedLoopPolesZ();
        canvas->ghost_zeros = model->uncompensatedLoopZerosZ();
        canvas->ghost_loop_gain_factor = base_z_gain;
        canvas->show_ghost_locus = chk_ghost_rl && chk_ghost_rl->isChecked();
        canvas->comp_poles = model->isControllerEnabledZ() ? model->cz_poles : std::vector<Complex>{};
        canvas->comp_zeros = model->isControllerEnabledZ() ? model->cz_zeros : std::vector<Complex>{};
        canvas->test_point = zt;
        canvas->is_on_rl = on_rl;
        canvas->repaint();

        if (notify) model->notify("z_plane");
    }
};