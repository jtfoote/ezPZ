#pragma once
#include "CoreAndWidgets.h"


class AppSettingsDialog : public QDialog {
    Q_OBJECT
public:
    SharedSystemModel* model;
    std::function<void()> onSettingsChanged;
    std::function<void()> onResetDefaults;
    std::function<void(int)> theme_cb;

    QComboBox* mode_combo;
    QSpinBox *sub1_spin, *ge1_spin;
    QWidget *sub1_wrap, *ge1_wrap;
    QCheckBox *step_round_chk, *omit_zeros_chk;
    QLabel* preview_lbl;

    AppSettingsDialog(SharedSystemModel* m,
                      std::function<void()> change_cb,
                      std::function<void()> reset_cb,
                      QWidget* parent = nullptr,
                      std::function<void(int)> on_theme_change = nullptr)
        : QDialog(parent), model(m),
          onSettingsChanged(std::move(change_cb)),
          onResetDefaults(std::move(reset_cb)),
          theme_cb(std::move(on_theme_change))
    {
        setWindowTitle("Settings");
        setMinimumWidth(460);
        setStyleSheet(QString("QDialog { background-color: %1; }").arg(Theme::BG_WINDOW));

        auto* main_l = new QVBoxLayout(this);
        main_l->setContentsMargins(0, 0, 0, 0);
        main_l->setSpacing(0);

        const QString combo_ss = QString(
            "QComboBox {"
            "  background-color: %1; color: %2; border: 1px solid %3;"
            "  border-radius: 2px; padding: 4px 8px; font-weight: bold; font-size: 11px;"
            "}"
            "QComboBox:hover { border-color: %4; }"
            "QComboBox::drop-down { border: none; width: 18px; }"
            "QComboBox QAbstractItemView {"
            "  background-color: %1; color: %2; selection-background-color: %4;"
            "  selection-color: #ffffff; border: 1px solid %3; padding: 4px; outline: 0;"
            "}"
        ).arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY, Theme::BORDER_INPUT, Theme::BORDER_FOCUS);

        const QString chk_ss = QString(
            "QCheckBox { color: %1; font-weight: bold; font-size: 11px; border: none; }"
        ).arg(Theme::TEXT_PRIMARY);

        auto makeStepper = [](int val, QSpinBox*& out_spin) {
            auto* wrap = new QWidget();
            wrap->setMinimumHeight(28);
            auto* hl = new QHBoxLayout(wrap);
            hl->setContentsMargins(0, 1, 0, 1);
            hl->setSpacing(4);

            out_spin = new QSpinBox();
            out_spin->setRange(0, 8);
            out_spin->setValue(val);
            out_spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
            out_spin->setAlignment(Qt::AlignCenter);
            out_spin->setFixedHeight(26);
            out_spin->setStyleSheet(QString(
                "QSpinBox { background-color: %1; color: %2; border: 1px solid %3; border-radius: 2px; padding: 0px 4px; font-family: Monospace; font-weight: bold; font-size: 11px; }"
                "QSpinBox:disabled { background-color: %4; color: %5; border-color: %6; }"
            ).arg(Theme::BG_INPUT, Theme::TEXT_PRIMARY, Theme::BORDER_INPUT,
                  Theme::BG_PANEL, Theme::TEXT_MUTED, Theme::BORDER_PANEL));

            auto makeStepBtn = [&](const QString& sym) {
                auto* b = new QPushButton(sym);
                b->setCursor(Qt::PointingHandCursor);
                b->setFixedSize(26, 26);
                b->setStyleSheet(QString(
                    "QPushButton { background-color: %1; color: %2; border: 1px solid %3; border-radius: 2px; padding: 0px; font-family: Monospace; font-weight: bold; font-size: 12px; }"
                    "QPushButton:hover { background-color: %4; color: %5; border-color: %6; }"
                    "QPushButton:disabled { background-color: %7; color: %8; border-color: %9; }"
                ).arg(Theme::BG_PANEL_ALT, Theme::TEXT_SECONDARY, Theme::BORDER_INPUT,
                      Theme::BG_KEY_NUM, Theme::TEXT_PRIMARY, Theme::BORDER_FOCUS,
                      Theme::BG_PANEL, Theme::TEXT_MUTED, Theme::BORDER_PANEL));
                return b;
            };

            auto* dec_btn = makeStepBtn("−");
            auto* inc_btn = makeStepBtn("+");
            connect(dec_btn, &QPushButton::clicked, out_spin, &QSpinBox::stepDown);
            connect(inc_btn, &QPushButton::clicked, out_spin, &QSpinBox::stepUp);

            hl->addWidget(dec_btn);
            hl->addWidget(out_spin, 1);
            hl->addWidget(inc_btn);
            return wrap;
        };

        // 1. Numerical Formatting & Precision Section
        auto* prec_card = makeCard();
        auto* pl = new QVBoxLayout(prec_card);
        pl->setContentsMargins(16, 12, 16, 12);
        pl->setSpacing(8);

        pl->addWidget(makeSectionHeader("Numerical Formatting & Precision"));

        auto* pgrid = new QGridLayout();
        pgrid->setHorizontalSpacing(10);
        pgrid->setVerticalSpacing(6);

        auto mkLbl = [](const QString& t) {
            auto* l = new QLabel(t);
            l->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 11px; border: none;").arg(Theme::TEXT_SECONDARY));
            return l;
        };

        mode_combo = new QComboBox();
        mode_combo->setCursor(Qt::PointingHandCursor);
        mode_combo->addItems({
            "Classroom Rule (0 < |x| < 1 vs. |x| ≥ 1)",
            "Fixed Decimal Places (All Values)",
            "Auto Precision"
        });
        if (PRECISION.mode == "class") mode_combo->setCurrentIndex(0);
        else if (PRECISION.mode == "fixed") mode_combo->setCurrentIndex(1);
        else mode_combo->setCurrentIndex(2);
        mode_combo->setStyleSheet(combo_ss);

        sub1_wrap = makeStepper(PRECISION.dec_sub1, sub1_spin);
        ge1_wrap  = makeStepper(PRECISION.dec_ge1,  ge1_spin);

        pgrid->addWidget(mkLbl("Rounding Mode:"),                  0, 0); pgrid->addWidget(mode_combo, 0, 1);
        pgrid->addWidget(mkLbl("Decimals for 0 < |x| < 1:"),       1, 0); pgrid->addWidget(sub1_wrap,  1, 1);
        pgrid->addWidget(mkLbl("Decimals for |x| ≥ 1 (or Fixed):"),2, 0); pgrid->addWidget(ge1_wrap,   2, 1);
        pgrid->setColumnStretch(1, 1);
        pl->addLayout(pgrid);

        step_round_chk = new QCheckBox("Intermediate Step-Rounding (Step-Round)");
        step_round_chk->setChecked(PRECISION.step_round);
        step_round_chk->setStyleSheet(chk_ss);
        pl->addWidget(step_round_chk);

        auto* sr_hint = new QLabel("Rounds intermediate synthesis values (such as ζ from %OS and ωn before solving Kp/Kd) to match hand-worked solutions.");
        sr_hint->setWordWrap(true);
        sr_hint->setStyleSheet(QString("color: %1; font-size: 10px; border: none;").arg(Theme::TEXT_MUTED));
        pl->addWidget(sr_hint);

        omit_zeros_chk = new QCheckBox("Omit Trailing Zeros (e.g. 2.500 -> 2.5, 4.00 -> 4)");
        omit_zeros_chk->setChecked(PRECISION.omit_trailing_zeros);
        omit_zeros_chk->setStyleSheet(chk_ss);
        pl->addWidget(omit_zeros_chk);

        preview_lbl = new QLabel();
        preview_lbl->setStyleSheet(QString(
            "background-color: %1; color: %2; font-family: Monospace; font-size: 11px; padding: 8px 10px; border: none; border-left: 3px solid %3;"
        ).arg(Theme::BG_PANEL_ALT, Theme::TEXT_PRIMARY, Theme::BORDER_FOCUS));
        pl->addWidget(preview_lbl);
        main_l->addWidget(prec_card);

        // 2. Appearance Section
        auto* app_card = makeCard();
        auto* al = new QVBoxLayout(app_card);
        al->setContentsMargins(16, 12, 16, 12);
        al->setSpacing(8);

        al->addWidget(makeSectionHeader("Appearance"));

        auto* theme_row = new QHBoxLayout();
        theme_row->setSpacing(10);
        auto* theme_lbl = mkLbl("Color Theme:");

        auto* theme_combo = new QComboBox();
        theme_combo->setCursor(Qt::PointingHandCursor);
        theme_combo->addItems(Theme::themeNames());
        theme_combo->setCurrentIndex(std::clamp(model->theme_index, 0, static_cast<int>(Theme::themeNames().size()) - 1));
        theme_combo->setStyleSheet(combo_ss);

        connect(theme_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
            if (idx >= 0) {
                if (theme_cb) {
                    theme_cb(idx);
                } else {
                    model->theme_index = idx;
                    Theme::setTheme(idx);
                }
                QSettings s("ControlSuite", "UnifiedControlSuite");
                model->saveToSettings(s);
            }
        });

        theme_row->addWidget(theme_lbl);
        theme_row->addWidget(theme_combo, 1);
        al->addLayout(theme_row);
        main_l->addWidget(app_card);

        // 3. Flush Footer Bar
        auto* footer = new QFrame();
        footer->setStyleSheet(QString("QFrame { background-color: %1; border: none; border-top: 1px solid %2; }")
                              .arg(Theme::BG_HEADER, Theme::BORDER_PANEL));
        auto* bot_row = new QHBoxLayout(footer);
        bot_row->setContentsMargins(16, 10, 16, 10);

        auto* reset_btn = makeActionBtn("Reset to Defaults", Theme::ACCENT_POLE, Theme::BG_PANEL);
        auto* close_btn = makeActionBtn("Close", Theme::TEXT_PRIMARY, Theme::BG_PANEL_ALT);
        bot_row->addWidget(reset_btn);
        bot_row->addStretch(1);
        bot_row->addWidget(close_btn);
        main_l->addWidget(footer);

        auto applyChanges = [this]() {
            int idx = mode_combo->currentIndex();
            PRECISION.mode = (idx == 0) ? "class" : ((idx == 1) ? "fixed" : "auto");
            PRECISION.dec_sub1 = sub1_spin->value();
            PRECISION.dec_ge1  = ge1_spin->value();
            PRECISION.step_round = step_round_chk->isChecked();
            PRECISION.omit_trailing_zeros = omit_zeros_chk->isChecked();

            sub1_wrap->setEnabled(idx == 0);
            ge1_wrap->setEnabled(idx != 2);

            preview_lbl->setText(QString("Active Rule : %1\nSample < 1  : 0.45000  ->  %2\nSample ≥ 1  : 24.0000  ->  %3")
                .arg(QString::fromStdString(PRECISION.summaryLabel()))
                .arg(QString::fromStdString(PRECISION.fmt(0.45000)))
                .arg(QString::fromStdString(PRECISION.fmt(24.0000))));

            if (onSettingsChanged) onSettingsChanged();
        };

        connect(mode_combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [applyChanges](int) { applyChanges(); });
        connect(sub1_spin,  QOverload<int>::of(&QSpinBox::valueChanged),         this, [applyChanges](int) { applyChanges(); });
        connect(ge1_spin,   QOverload<int>::of(&QSpinBox::valueChanged),         this, [applyChanges](int) { applyChanges(); });
        connect(step_round_chk, &QCheckBox::toggled, this, [applyChanges](bool) { applyChanges(); });
        connect(omit_zeros_chk, &QCheckBox::toggled, this, [applyChanges](bool) { applyChanges(); });

        connect(reset_btn, &QPushButton::clicked, this, [this]() {
            if (onResetDefaults) onResetDefaults();
        });
        connect(close_btn, &QPushButton::clicked, this, &QDialog::accept);

        applyChanges();
    }
};