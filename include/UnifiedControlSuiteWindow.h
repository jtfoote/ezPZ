#pragma once
#include "BlockDiagramStudioTab.h"
#include "DiscreteTimeResponseTab.h"
#include "FormulaCheatSheetTab.h"
#include "FrequencyResponseTab.h"
#include "PIDTimeResponseTab.h"
#include "RootLocusTab.h"
#include "RouthHurwitzTab.h"
#include "ScientificCalculatorTab.h"
#include "AppSettingsDialog.h"
#include "SignalPlotterTab.h"
#include "ZPlaneFilterTab.h"
#include <QSvgRenderer>
#include <QPointer>


// =============================================================================
// Main Unified Application Window (Flush Left Vertical Rail + 10 Workspaces)
// =============================================================================
class UnifiedControlSuiteWindow : public QMainWindow {
    Q_OBJECT
public:
    SharedSystemModel model;
    QStackedWidget* stack = nullptr;
    std::vector<QPushButton*> rail_btns;
    std::vector<QString> rail_icon_paths;
    QPushButton* sync_btn = nullptr;
    QPushButton* update_btn = nullptr;
    QPushButton* settings_btn = nullptr;
    QPointer<AppSettingsDialog> settings_dlg;
    QString latest_release_url = "https://github.com/jtfoote/ezPZ/releases/latest";

    RootLocusTab* rl_tab;
    PIDTimeResponseTab* pid_tab;
    ZPlaneFilterTab* zp_tab;
    DiscreteTimeResponseTab* dsim_tab;
    ScientificCalculatorTab* calc_tab;
    FormulaCheatSheetTab* cheat_tab;
    BlockDiagramStudioTab* block_tab;
    FrequencyResponseTab* freq_tab;
    RouthHurwitzTab* routh_tab;
    SignalPlotterTab* sig_tab;

    explicit UnifiedControlSuiteWindow(QWidget* parent = nullptr) : QMainWindow(parent) {
        setWindowTitle("ezPZ — Control & DSP Workbench");
        setWindowIcon(QIcon(":/ezpz.svg"));
        resize(1120, 700);
        setStyleSheet(QString("QMainWindow { background-color: %1; }").arg(Theme::BG_WINDOW));

        QSettings settings("ControlSuite", "ezPZ");
        model.loadFromSettings(settings);
        int saved_theme = model.theme_index;
        Theme::setTheme(0); // Construct all widgets in canonical theme 0 first

        auto* central = new QWidget(this);
        setCentralWidget(central);
        auto* root_h = new QHBoxLayout(central);
        root_h->setContentsMargins(0, 0, 0, 0);
        root_h->setSpacing(0);

        // =====================================================================
        // Left Vertical Workspace Rail (48px flush bar, 1px right hairline)
        // =====================================================================
        auto* rail = new QFrame(this);
        rail->setFixedWidth(48);
        rail->setStyleSheet(QString(
            "QFrame { background-color: %1; border: none; border-right: 1px solid %2; }"
        ).arg(Theme::BG_HEADER, Theme::BORDER_PANEL));

        auto* rail_v = new QVBoxLayout(rail);
        rail_v->setContentsMargins(0, 8, 0, 8);
        rail_v->setSpacing(2);

        // Compact Brand Mark
        auto* brand = new QLabel("ezPZ");
        brand->setAlignment(Qt::AlignCenter);
        brand->setFixedHeight(28);
        brand->setStyleSheet(QString(
            "color: %1; font-family: Monospace; font-size: 13px; font-weight: bold; letter-spacing: 0.5px; border: none;"
        ).arg(Theme::TEXT_PRIMARY));
        rail_v->addWidget(brand);
        rail_v->addWidget(makeHairline());
        rail_v->addSpacing(4);

        struct RailSpec { QString icon_path; QString tip; };
        const std::vector<RailSpec> rail_specs = {
            {":/icons/s_rl.svg",          "1. s-Plane Root Locus"},
            {":/icons/timedomain.svg",   "2. Continuous Time & Controller Simulator"},
            {":/icons/z_rl.svg",          "3. z-Plane & Digital Filter Root Locus"},
            {":/icons/discrete.svg",      "4. Discrete Time & Filter Simulator"},
            {":/icons/calc.svg",          "5. Scientific & Symbolic Calculator"},
            {":/icons/formula.svg",      "6. Formulas & Reference Sheet"},
            {":/icons/block_diagram.svg", "7. Block Diagram Studio"},
            {":/icons/bode_plot.svg",          "8. Bode & Nyquist Frequency Response"},
            {":/icons/routh_hurwitz.svg",         "9. Routh-Hurwitz Stability Table"},
            {":/icons/fft.svg",           "10. Signal & Spectrum Analyzer"}
        };

        for (size_t i = 0; i < rail_specs.size(); ++i) {
            auto* b = new QPushButton(); // Icon-only button (no text)
            b->setCursor(Qt::PointingHandCursor);
            b->setIconSize(QSize(22, 22));
            b->setFixedHeight(42);
            b->setToolTip(rail_specs[i].tip);
            connect(b, &QPushButton::clicked, this, [this, i]() {
                switchTab(static_cast<int>(i));
            });
            rail_v->addWidget(b);
            rail_btns.push_back(b);
            rail_icon_paths.push_back(rail_specs[i].icon_path);
        }

        rail_v->addStretch(1);
        rail_v->addWidget(makeHairline());
        rail_v->addSpacing(4);

        // Update Badge (hidden unless a newer GitHub release is found)
        update_btn = new QPushButton();
        update_btn->setCursor(Qt::PointingHandCursor);
        update_btn->setIconSize(QSize(20, 20));
        update_btn->setFixedHeight(38);
        update_btn->setVisible(false);
        update_btn->setToolTip("A newer release of ezPZ is available on GitHub.");
        update_btn->setStyleSheet(QString(
            "QPushButton { background-color: transparent; border: none; padding: 0px; }"
            "QPushButton:hover { background-color: %1; }"
        ).arg(Theme::BG_PANEL));
        connect(update_btn, &QPushButton::clicked, this, [this]() {
            QDesktopServices::openUrl(QUrl(latest_release_url));
        });
        rail_v->addWidget(update_btn);

        // Sync Toggle
        sync_btn = new QPushButton(model.sync_enabled ? "Sync\nON" : "Sync\nOFF");
        sync_btn->setCursor(Qt::PointingHandCursor);
        sync_btn->setFixedHeight(36);
        sync_btn->setToolTip("Toggle cross-tab transfer function G(s) / H(z) synchronization");
        connect(sync_btn, &QPushButton::clicked, this, [this]() {
            model.sync_enabled = !model.sync_enabled;
            refreshSyncButtonStyle();
            if (model.sync_enabled) {
                int cur = stack->currentIndex();
                if (cur == 0 && rl_tab) {
                    model.poles = rl_tab->poles_card->getValues();
                    model.zeros = rl_tab->zeros_card->getValues();
                    rl_tab->fb_bar->syncToModelS(&model);
                } else if (cur == 1 && pid_tab) {
                    if (pid_tab->ctrl_card) pid_tab->ctrl_card->syncToModelS(&model);
                    model.poles = pid_tab->poles_card->getValues();
                    model.zeros = pid_tab->zeros_card->getValues();
                    pid_tab->fb_bar->syncToModelS(&model);
                } else if (cur == 7 && freq_tab && freq_tab->domain_combo->currentIndex() != 2) {
                    model.poles = freq_tab->poles_card->getValues();
                    model.zeros = freq_tab->zeros_card->getValues();
                    if (freq_tab->comp_card) freq_tab->comp_card->syncToModelS(&model);
                    freq_tab->fb_bar->syncToModelS(&model);
                }
                refreshAllTabs();
            }
        });
        rail_v->addWidget(sync_btn);

        // Settings Button
        settings_btn = new QPushButton();
        settings_btn->setCursor(Qt::PointingHandCursor);
        settings_btn->setIconSize(QSize(20, 20));
        settings_btn->setFixedHeight(38);
        settings_btn->setToolTip("Settings & Themes");
        settings_btn->setStyleSheet(QString(
            "QPushButton { background-color: transparent; border: none; padding: 0px; }"
            "QPushButton:hover { background-color: %1; }"
        ).arg(Theme::BG_PANEL));
        connect(settings_btn, &QPushButton::clicked, this, [this]() {
            if (settings_dlg) {
                settings_dlg->raise();
                settings_dlg->activateWindow();
                return;
            }
            settings_dlg = new AppSettingsDialog(
                &model,
                [this]() { refreshAllTabs(); },
                [this]() { model.resetToDefaults(); refreshAllTabs(); },
                this,
                [this](int new_theme_idx) {
                    applyThemeLive(new_theme_idx);
                }
            );
            settings_dlg->setAttribute(Qt::WA_DeleteOnClose);
            settings_dlg->show();
        });
        rail_v->addWidget(settings_btn);
        root_h->addWidget(rail);

        if (qApp) {
            qApp->installEventFilter(this);
        }

        // 10-Workspace Stack
        stack = new QStackedWidget();
        rl_tab = new RootLocusTab(&model, [this](double) {
            refreshAllTabs();
            switchTab(1);
        });
        pid_tab = new PIDTimeResponseTab(&model);
        zp_tab = new ZPlaneFilterTab(&model, [this](double) {
            refreshAllTabs();
            switchTab(3);
        });
        dsim_tab  = new DiscreteTimeResponseTab(&model);
        calc_tab  = new ScientificCalculatorTab(&model);
        cheat_tab = new FormulaCheatSheetTab(&model);
        block_tab = new BlockDiagramStudioTab(&model, [this](const std::vector<Complex>& p, const std::vector<Complex>& z, double k) {
            model.poles = p; model.zeros = z; model.plant_gain = k;
            if (!p.empty()) model.test_point = p[0];
            refreshAllTabs();
        });
        freq_tab  = new FrequencyResponseTab(&model);
        routh_tab = new RouthHurwitzTab(&model);
        sig_tab   = new SignalPlotterTab(&model);

        stack->addWidget(rl_tab);
        stack->addWidget(pid_tab);
        stack->addWidget(zp_tab);
        stack->addWidget(dsim_tab);
        stack->addWidget(calc_tab);
        stack->addWidget(cheat_tab);
        stack->addWidget(block_tab);
        stack->addWidget(freq_tab);
        stack->addWidget(routh_tab);
        stack->addWidget(sig_tab);
        root_h->addWidget(stack, 1);

        model.listeners.push_back([this](const std::string& src) {
            if (src != "root_locus")   rl_tab->loadFromModel();
            if (src != "pid_sim")      pid_tab->loadFromModel();
            if (src != "z_plane")      zp_tab->loadFromModel();
            if (src != "discrete_sim") dsim_tab->loadFromModel();
            if (src != "freq_resp")    freq_tab->loadFromModel();
            calc_tab->evaluateAll();
            cheat_tab->refreshBanner();
            routh_tab->loadFromModel();
        });

        if (settings.contains("calc/expressions")) {
            calc_tab->setExpressions(settings.value("calc/expressions").toStringList());
        }
        if (settings.contains("win/geometry")) {
            restoreGeometry(settings.value("win/geometry").toByteArray());
        }
        if (QScreen* screen = QGuiApplication::primaryScreen()) {
            QRect avail = screen->availableGeometry();
            if (width() > avail.width() || height() > avail.height()) {
                resize(std::min(width(), avail.width()), std::min(height(), avail.height()));
                move(avail.topLeft());
            }
        }
        int last_tab = std::clamp(settings.value("win/active_tab", 0).toInt(), 0, 9);
        switchTab(last_tab);

        applyThemeLive(saved_theme, 0);
        checkForUpdates();
    }

    static QIcon loadTintedSvgIcon(const QString& res_path, const QString& hex_color, int px = 22) {
        QFile f(res_path);
        if (!f.open(QIODevice::ReadOnly)) return QIcon();
        QByteArray data = f.readAll();
        data.replace("currentColor", hex_color.toUtf8());

        QSvgRenderer renderer(data);
        if (!renderer.isValid()) return QIcon();

        QImage img(px * 2, px * 2, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);

        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        renderer.render(&p, QRectF(0, 0, px * 2, px * 2));
        p.end(); // Flush and release painter BEFORE creating QPixmap/QIcon

        QPixmap pm = QPixmap::fromImage(img);
        pm.setDevicePixelRatio(2.0);
        return QIcon(pm);
    }

    void refreshRailStyles(int active_idx) {
        QString act_ss = QString(
            "QPushButton { background-color: %1; border: none; border-left: 2px solid %2; padding: 0px; }"
        ).arg(Theme::BG_PANEL_ALT, Theme::BORDER_FOCUS);
        QString idle_ss = QString(
            "QPushButton { background-color: transparent; border: none; border-left: 2px solid transparent; padding: 0px; }"
            "QPushButton:hover { background-color: %1; }"
        ).arg(Theme::BG_PANEL);

        for (size_t i = 0; i < rail_btns.size(); ++i) {
            bool act = (static_cast<int>(i) == active_idx);
            rail_btns[i]->setStyleSheet(act ? act_ss : idle_ss);
            if (i < rail_icon_paths.size()) {
                rail_btns[i]->setIcon(loadTintedSvgIcon(
                    rail_icon_paths[i],
                    act ? Theme::TEXT_PRIMARY : Theme::TEXT_MUTED,
                    22
                ));
            }
        }
        if (update_btn) {
            update_btn->setIcon(loadTintedSvgIcon(":/icons/update.svg", Theme::ACCENT_ZERO, 20));
        }
        if (settings_btn) {
            settings_btn->setIcon(loadTintedSvgIcon(":/icons/settings.svg", Theme::TEXT_MUTED, 20));
        }
    }

    void refreshSyncButtonStyle() {
        if (!sync_btn) return;
        sync_btn->setText(model.sync_enabled ? "Sync\nON" : "Sync\nOFF");
        sync_btn->setStyleSheet(QString(
            "QPushButton { background-color: transparent; color: %1; border: none; font-family: Monospace; font-size: 10px; font-weight: bold; }"
            "QPushButton:hover { background-color: %2; }"
        ).arg(model.sync_enabled ? Theme::ACCENT_PID : Theme::TEXT_MUTED, Theme::BG_PANEL_ALT));
    }

    void activateIndependentTabState(int idx) {
        if (model.sync_enabled) return;

        if (idx == 0 && rl_tab) {
            model.poles = rl_tab->poles_card->getValues();
            model.zeros = rl_tab->zeros_card->getValues();
            rl_tab->fb_bar->syncToModelS(&model);
            rl_tab->evaluateCurrent(false);
        } else if (idx == 1 && pid_tab) {
            if (pid_tab->ctrl_card) pid_tab->ctrl_card->syncToModelS(&model);
            model.poles = pid_tab->poles_card->getValues();
            model.zeros = pid_tab->zeros_card->getValues();
            pid_tab->fb_bar->syncToModelS(&model);
            pid_tab->runSimulation(false);
        } else if (idx == 2 && zp_tab) {
            model.z_poles = zp_tab->poles_card->getValues();
            model.z_zeros = zp_tab->zeros_card->getValues();
            zp_tab->fb_bar->syncToModelZ(&model);
            zp_tab->evaluateCurrent(false);
        } else if (idx == 3 && dsim_tab) {
            model.z_poles = dsim_tab->poles_card->getValues();
            model.z_zeros = dsim_tab->zeros_card->getValues();
            dsim_tab->fb_bar->syncToModelZ(&model);
            dsim_tab->runSimulation(false);
        } else if (idx == 7 && freq_tab) {
            if (freq_tab->domain_combo->currentIndex() != 2) {
                model.poles = freq_tab->poles_card->getValues();
                model.zeros = freq_tab->zeros_card->getValues();
                if (freq_tab->comp_card) freq_tab->comp_card->syncToModelS(&model);
                freq_tab->fb_bar->syncToModelS(&model);
            } else {
                model.z_poles = freq_tab->poles_card->getValues();
                model.z_zeros = freq_tab->zeros_card->getValues();
                freq_tab->fb_bar->syncToModelZ(&model);
            }
            freq_tab->evaluateCurrent(false);
        }
    }

    void switchTab(int idx) {
        if (idx < 0 || idx >= stack->count()) return;
        stack->setCurrentIndex(idx);
        refreshRailStyles(idx);
        activateIndependentTabState(idx);
    }

    void refreshAllTabs() {
        rl_tab->loadFromModel();
        pid_tab->loadFromModel();
        zp_tab->loadFromModel();
        dsim_tab->loadFromModel();
        freq_tab->loadFromModel();
        calc_tab->evaluateAll();
        cheat_tab->refreshBanner();
        routh_tab->loadFromModel();
    }

    void checkForUpdates() {
        auto* nam = new QNetworkAccessManager(this);
        QNetworkRequest req(QUrl("https://api.github.com/repos/jtfoote/ezPZ/releases/latest"));
        req.setRawHeader("Accept", "application/vnd.github+json");
        req.setRawHeader("User-Agent", "ezPZ-Desktop-UpdateChecker");
        req.setTransferTimeout(5000);

        QNetworkReply* reply = nam->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, nam]() {
            reply->deleteLater();
            nam->deleteLater();

            if (reply->error() != QNetworkReply::NoError) return;

            const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
            if (!doc.isObject()) return;

            const QJsonObject obj = doc.object();
            const QString tag = obj.value("tag_name").toString().trimmed();
            if (tag.isEmpty()) return;

            const QString clean_remote = (tag.startsWith('v') || tag.startsWith('V'))
                                        ? tag.mid(1) : tag;

            #ifdef EZPZ_VERSION
            const QString clean_local = QStringLiteral(EZPZ_VERSION);
            #else
            const QString clean_local = QStringLiteral("1.0.0");
            #endif

            const QVersionNumber remote_ver = QVersionNumber::fromString(clean_remote);
            const QVersionNumber local_ver  = QVersionNumber::fromString(clean_local);

            if (!remote_ver.isNull() && !local_ver.isNull() && remote_ver > local_ver) {
                const QString html_url = obj.value("html_url").toString();
                if (!html_url.isEmpty()) {
                    latest_release_url = html_url;
                }
                if (update_btn) {
                    update_btn->setToolTip(
                        QString("Update available: ezPZ %1 (running v%2)\nClick to open the GitHub Release page.")
                            .arg(tag, clean_local)
                    );
                    update_btn->setVisible(true);
                }
            }
        });
    }

    void applyThemeLive(int target_theme_idx, int source_theme_idx = -1) {
        if (source_theme_idx >= 0) {
            Theme::setTheme(source_theme_idx);
        }
        std::vector<QString> old_c = Theme::currentPaletteVector();

        Theme::setTheme(target_theme_idx);
        model.theme_index = target_theme_idx;
        model.light_mode  = Theme::is_light;

        std::vector<QString> new_c = Theme::currentPaletteVector();

        auto swapSheetStr = [&](QString ss) -> QString {
            if (ss.isEmpty()) return ss;
            for (size_t i = 0; i < old_c.size(); ++i) {
                ss.replace(old_c[i], QString("__THEME_TOK_%1__").arg(i), Qt::CaseInsensitive);
            }
            for (size_t i = 0; i < new_c.size(); ++i) {
                ss.replace(QString("__THEME_TOK_%1__").arg(i), new_c[i]);
            }
            return ss;
        };

        if (qApp) {
            QPalette pal = qApp->palette();
            pal.setColor(QPalette::Window, QColor(Theme::BG_WINDOW));
            pal.setColor(QPalette::WindowText, QColor(Theme::TEXT_PRIMARY));
            pal.setColor(QPalette::Base, QColor(Theme::BG_INPUT));
            pal.setColor(QPalette::AlternateBase, QColor(Theme::BG_PANEL_ALT));
            pal.setColor(QPalette::Text, QColor(Theme::TEXT_PRIMARY));
            pal.setColor(QPalette::Button, QColor(Theme::BG_INPUT));
            pal.setColor(QPalette::ButtonText, QColor(Theme::TEXT_PRIMARY));
            pal.setColor(QPalette::Highlight, QColor(Theme::BORDER_FOCUS));
            pal.setColor(QPalette::HighlightedText, QColor(Theme::BG_WINDOW));
            pal.setColor(QPalette::Mid, QColor(Theme::BORDER_INPUT));
            pal.setColor(QPalette::Dark, QColor(Theme::BORDER_INPUT));
            qApp->setPalette(pal);

            qApp->setStyleSheet(Theme::buildGlobalStyleSheet());
        }

        this->setStyleSheet(swapSheetStr(this->styleSheet()));
        for (QWidget* w : this->findChildren<QWidget*>()) {
            if (!w->styleSheet().isEmpty()) {
                w->setStyleSheet(swapSheetStr(w->styleSheet()));
            }
            if (auto* mw = dynamic_cast<MathFormulaWidget*>(w)) {
                if (mw->bg_color.isValid() && mw->bg_color.alpha() > 0) {
                    mw->bg_color = QColor(swapSheetStr(mw->bg_color.name()));
                }
                mw->fg_color = QColor(swapSheetStr(mw->fg_color.name()));
            }
            w->update();
        }
        refreshRailStyles(stack ? stack->currentIndex() : 0);
        refreshSyncButtonStyle();
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress) {
            auto* ke = static_cast<QKeyEvent*>(event);
            if ((ke->modifiers() & (Qt::AltModifier | Qt::ControlModifier | Qt::ShiftModifier | Qt::MetaModifier)) == Qt::AltModifier) {
                if (ke->key() == Qt::Key_Left || ke->key() == Qt::Key_Right ||
                    ke->key() == Qt::Key_Up   || ke->key() == Qt::Key_Down) {
                    if (event->type() == QEvent::ShortcutOverride) {
                        event->accept();
                        return true;
                    }
                    if (stack && stack->count() > 0 && this->isActiveWindow()) {
                        int delta = (ke->key() == Qt::Key_Left || ke->key() == Qt::Key_Up) ? -1 : 1;
                        int next_i = (stack->currentIndex() + delta + stack->count()) % stack->count();
                        switchTab(next_i);
                        event->accept();
                        return true;
                    }
                }
            }
        }
        return QMainWindow::eventFilter(watched, event);
    }

    void closeEvent(QCloseEvent* event) override {
        QSettings settings("ControlSuite", "ezPZ");
        settings.setValue("calc/expressions", calc_tab->getExpressions());
        settings.setValue("win/active_tab", stack->currentIndex());
        settings.setValue("win/geometry", saveGeometry());

        if (rl_tab && rl_tab->comp_card) {
            rl_tab->comp_card->syncToModelS(&model);
            if (model.comp_enabled_s) {
                model.syncCompensatorToPidGains();
            }
        }
        if (rl_tab && rl_tab->chk_ghost_rl) {
            settings.setValue("rl/ghost_rl", rl_tab->chk_ghost_rl->isChecked());
        }
        if (zp_tab && zp_tab->comp_z_card) {
            zp_tab->comp_z_card->syncToModelZ(&model);
        }
        model.saveToSettings(settings);

        QMainWindow::closeEvent(event);
    }
};


// =============================================================================
// CLI Runner & Entry Point
// =============================================================================
inline int runCli(int argc, char* argv[]) {
    SharedSystemModel model;
    bool do_sim = false, do_dsim = false, no_pid = false;
    std::optional<Complex> test_pt;
    std::vector<std::string> calc_exprs;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        auto nextVal = [&]() -> std::string { return (i + 1 < argc) ? argv[++i] : ""; };

        if (arg == "--num") model.zeros = parsePolynomialInput(nextVal()).roots;
        else if (arg == "--den") model.poles = parsePolynomialInput(nextVal()).roots;
        else if (arg == "--znum") model.z_zeros = parsePolynomialInput(nextVal()).roots;
        else if (arg == "--zden") model.z_poles = parsePolynomialInput(nextVal()).roots;
        else if (arg == "--gain") model.plant_gain = std::stod(nextVal());
        else if (arg == "--rmag") model.input_magnitude = std::stod(nextVal());
        else if (arg == "--kp") model.kp = std::stod(nextVal());
        else if (arg == "--ki") model.ki = std::stod(nextVal());
        else if (arg == "--kd") model.kd = std::stod(nextVal());
        else if (arg == "--no-pid") { no_pid = true; model.setControllerEnabledS(false); model.setControllerEnabledZ(false); }
        else if (arg == "--simulate") do_sim = true;
        else if (arg == "--dsimulate") do_dsim = true;
        else if (arg == "--point") {
            std::string p = nextVal();
            auto comma = p.find(',');
            double re = std::stod(p.substr(0, comma));
            double im = (comma != std::string::npos) ? std::stod(p.substr(comma + 1)) : 0.0;
            test_pt = Complex(re, im);
        } else if (arg == "--calc") {
            while (i + 1 < argc && argv[i + 1][0] != '-') calc_exprs.push_back(argv[++i]);
        }
    }

    if (test_pt.has_value()) {
        auto ev = evaluateTransferFunction(model.poles, model.zeros, test_pt.value(), 1.0);
        std::cout << "=== 1. s-Plane Root Locus Evaluation ===\n"
                  << "  Test Point s : " << PRECISION.fmtComplex(test_pt.value()) << "\n"
                  << "  Angle ∠G(s)  : " << PRECISION.fmt(ev.angle_deg) << " deg\n"
                  << "  Mag |G(s)|   : " << PRECISION.fmt(ev.magnitude) << "\n"
                  << "  RL Gain K    : " << PRECISION.fmt(ev.rl_gain_k) << "\n";
    }
    if (do_sim) {
        SimulationConfig cfg;
        cfg.poles = model.poles; cfg.zeros = model.zeros;
        cfg.plant_gain = model.plant_gain; cfg.input_magnitude = model.input_magnitude;
        cfg.pid_enabled = !no_pid;
        cfg.kp = model.kp; cfg.ki = model.ki; cfg.kd = model.kd;
        auto res = ComplexTransferFunctionSimulator::evaluate(cfg);
        model.last_sim_result = res;
        std::cout << "=== 2. Continuous Time Response Simulation ===\n"
                  << "  Controller   : " << (cfg.pid_enabled ? "PID Active" : "PID Disabled (C(s) = 1)") << "\n"
                  << "  Stability    : " << res.stability_state << " (" << res.damping_regime << ")\n"
                  << "  Damping ζ    : " << PRECISION.fmt(res.zeta) << " | ωn = " << PRECISION.fmt(res.omega_n) << " rad/s\n"
                  << "  Overshoot    : " << PRECISION.fmt(res.overshoot_pct) << "% | Peak = " << PRECISION.fmt(res.peak_value) << "\n"
                  << "  Settling Ts  : " << PRECISION.fmt(res.settling_time) << " s | Rise Tr = " << PRECISION.fmt(res.rise_time) << " s\n"
                  << "  S.S.E.       : " << PRECISION.fmt(res.steady_state_error) << " (" << PRECISION.fmt(res.relative_error_pct) << "%)\n";
    }
    if (do_dsim) {
        DiscreteSimulationConfig dcfg;
        dcfg.z_poles = model.z_poles; dcfg.z_zeros = model.z_zeros;
        dcfg.filter_gain = model.filter_gain; dcfg.ts = model.ts;
        dcfg.pid_enabled = !no_pid;
        auto dres = DiscreteFilterSimulator::evaluate(dcfg);
        std::cout << "=== 4. Discrete Time Response Simulation ===\n"
                  << "  Diff Eq      : " << dres.diff_eq_str << "\n"
                  << "  Stability    : " << dres.stability_state << " (max|z| = " << PRECISION.fmt(dres.max_pole_mag) << ")\n"
                  << "  S.S.E.       : " << PRECISION.fmt(dres.steady_state_error) << "\n";
    }
    if (!calc_exprs.empty()) {
        ScientificCalcEngine eng(&model);
        std::cout << "=== 5. Scientific Calculator ===\n";
        for (const auto& ex : calc_exprs) {
            auto out = eng.evalLine(ex);
            std::cout << "  " << ex << "  -->  " << (out.ok ? out.formatted_dec : ("ERROR: " + out.error_msg)) << "\n";
        }
    }
    return 0;
}