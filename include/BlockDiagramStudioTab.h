#pragma once
#include "BlockDiagramCanvas.h"

class BlockDiagramStudioTab : public QWidget {
    Q_OBJECT
public:
    SharedSystemModel* model;
    std::function<void(const std::vector<Complex>&, const std::vector<Complex>&, double)> onManualPush;

    std::vector<DiagramNode> nodes;
    std::vector<DiagramEdge> edges;
    std::optional<DiagramSolution> last_sol;
    int id_counter = 20;
    bool updating_inspector = false;

    QLineEdit *lbl_edit, *num_edit, *den_edit;
    MathFormulaWidget *geq_math_w, *ts_math_w;
    QLabel *geq_pz_lbl, *ts_pz_lbl, *status_lbl;
    BlockDiagramCanvas* canvas;

    QPushButton *push_g_btn = nullptr;
    QPushButton *push_t_btn = nullptr;

    void setStatusBanner(const QString& text, const QString& fg_col, const QString& stripe_col, bool bold = false) {
        if (!status_lbl) return;
        status_lbl->setStyleSheet(QString(
            "QLabel { background-color: %1; color: %2; border: none; border-left: 3px solid %3; "
            "padding: 5px 8px; font-size: 10px; font-weight: %4; }"
        ).arg(Theme::BG_PANEL_ALT, fg_col, stripe_col, bold ? "bold" : "normal"));
        status_lbl->setText(text);
    }

    BlockDiagramStudioTab(SharedSystemModel* m,
                          std::function<void(const std::vector<Complex>&, const std::vector<Complex>&, double)> push_cb,
                          QWidget* parent = nullptr)
        : QWidget(parent), model(m), onManualPush(std::move(push_cb))
    {
        auto* root_l = new QHBoxLayout(this);
        root_l->setContentsMargins(0, 0, 0, 0);
        auto* splitter = new QSplitter(Qt::Horizontal, this);
        splitter->setHandleWidth(2);
        root_l->addWidget(splitter);

        auto* left_w = new QWidget();
        auto* left_l = new QVBoxLayout(left_w);
        left_l->setContentsMargins(0, 0, 0, 0);
        left_l->setSpacing(0);

        // 1. Palette & Templates Section
        auto* tools_card = makeCard();
        auto* tl = new QVBoxLayout(tools_card);
        tl->setContentsMargins(10, 8, 10, 8);
        tl->setSpacing(6);
        tl->addWidget(makeSectionHeader("Builder & Templates"));

        auto* add_row = new FlowLayout(nullptr, 0, 5, 4);
        auto* b_blk = makeActionBtn("+ Block G(s)", Theme::TEXT_PRIMARY, Theme::BG_PANEL_ALT);
        auto* b_sum = makeActionBtn("+ Sum Σ",      Theme::TEXT_PRIMARY, Theme::BG_PANEL_ALT);
        auto* b_br  = makeActionBtn("+ Branch •",   Theme::TEXT_PRIMARY, Theme::BG_PANEL_ALT);
        add_row->addWidget(b_blk); add_row->addWidget(b_sum); add_row->addWidget(b_br);
        tl->addLayout(add_row);

        auto* tmpl_row = new FlowLayout(nullptr, 0, 5, 4);
        for (const auto& [lbl, key] : std::vector<std::pair<QString, std::string>>{
            {"Unity Feedback", "unity"}, {"G1·G2 + H1", "cascade"}, {"Inner + Outer", "nested"}, {"Parallel FF", "parallel"}
        }) {
            auto* b = makeActionBtn(lbl, Theme::TEXT_SECONDARY, Theme::BG_INPUT);
            connect(b, &QPushButton::clicked, this, [this, key]() { loadTemplate(key); });
            tmpl_row->addWidget(b);
        }
        tl->addLayout(tmpl_row);
        left_l->addWidget(tools_card);

        // 2. Selected Block / Wire Inspector Section
        auto* insp_card = makeCard();
        auto* il = new QVBoxLayout(insp_card);
        il->setContentsMargins(10, 8, 10, 8);
        il->setSpacing(6);

        auto* ihdr = new QHBoxLayout();
        ihdr->setContentsMargins(0, 0, 0, 0);
        auto* del_btn = makeActionBtn("Delete ⌫", Theme::BANNER_ERR_FG, Theme::BG_PANEL_ALT);
        del_btn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        ihdr->addWidget(makeSectionHeader("Selected Element"), 1);
        ihdr->addWidget(del_btn);
        il->addLayout(ihdr);

        auto* igrid = new QGridLayout();
        igrid->setContentsMargins(0, 0, 0, 0);
        igrid->setHorizontalSpacing(6);
        igrid->setVerticalSpacing(4);
        lbl_edit = makeDarkEntry("G1(s)");
        num_edit = makeDarkEntry("2");
        den_edit = makeDarkEntry("s + 1");
        auto* l1 = new QLabel("Label:");
        l1->setStyleSheet(QString("color: %1; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_MUTED));
        auto* l2 = new QLabel("Num(s):");
        l2->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_SECONDARY));
        auto* l3 = new QLabel("Den(s):");
        l3->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; font-weight: bold; border: none;").arg(Theme::TEXT_SECONDARY));
        igrid->addWidget(l1, 0, 0); igrid->addWidget(lbl_edit, 0, 1);
        igrid->addWidget(l2, 1, 0); igrid->addWidget(num_edit, 1, 1);
        igrid->addWidget(l3, 2, 0); igrid->addWidget(den_edit, 2, 1);
        igrid->setColumnStretch(1, 1);
        il->addLayout(igrid);

        auto* ibar = new FlowLayout(nullptr, 0, 5, 4);
        auto* apply_b = makeActionBtn("Apply ↵",          Theme::TEXT_PRIMARY,   Theme::BG_PANEL_ALT);
        auto* flip_b  = makeActionBtn("Flip Sign (±)",    Theme::TEXT_PRIMARY,   Theme::BG_PANEL_ALT);
        auto* rev_b   = makeActionBtn("Reverse (A⇄B)",    Theme::TEXT_SECONDARY, Theme::BG_PANEL_ALT);
        rev_b->setToolTip("Swap source and destination direction of the selected wire");
        ibar->addWidget(apply_b); ibar->addWidget(flip_b); ibar->addWidget(rev_b);
        il->addLayout(ibar);
        left_l->addWidget(insp_card);

        // 3. Reduced Equivalent G_eq(s) & T(s) Section + Manual Push
        auto* res_card = makeCard();
        auto* rl = new QVBoxLayout(res_card);
        rl->setContentsMargins(10, 8, 10, 8);
        rl->setSpacing(6);
        rl->addWidget(makeSectionHeader("Reduced Transfer Functions"));

        geq_math_w = new MathFormulaWidget("", QColor(Theme::ACCENT_ZERO), QColor(Theme::BG_INPUT), 10);
        geq_pz_lbl = new QLabel("Poles: — | Zeros: —");
        geq_pz_lbl->setWordWrap(true);
        geq_pz_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; border: none;").arg(Theme::TEXT_SECONDARY));
        rl->addWidget(geq_math_w);
        rl->addWidget(geq_pz_lbl);

        ts_math_w = new MathFormulaWidget("", QColor(Theme::ACCENT_LOCUS), QColor(Theme::BG_INPUT), 10);
        ts_pz_lbl = new QLabel("Poles: — | Zeros: —");
        ts_pz_lbl->setWordWrap(true);
        ts_pz_lbl->setStyleSheet(QString("color: %1; font-family: Monospace; font-size: 10px; border: none;").arg(Theme::TEXT_SECONDARY));
        rl->addWidget(ts_math_w);
        rl->addWidget(ts_pz_lbl);

        push_g_btn = new QPushButton("Export G_eq(s) → Suite Plant");
        push_g_btn->setCursor(Qt::PointingHandCursor);
        push_t_btn = new QPushButton("Export Closed-Loop T(s) → Suite Plant");
        push_t_btn->setCursor(Qt::PointingHandCursor);
        rl->addWidget(push_g_btn);
        rl->addWidget(push_t_btn);

        status_lbl = new QLabel("");
        status_lbl->setWordWrap(true);
        setStatusBanner("Isolated Workspace: Changes here do not overwrite Tabs 1–6 until you click Export.",
                        Theme::TEXT_SECONDARY, Theme::BORDER_INPUT);
        rl->addWidget(status_lbl);
        left_l->addWidget(res_card);
        left_l->addStretch(1);

        // Right Canvas Panel (Flush PlotHeaderBar + Full-Bleed Canvas + Slim Footer)
        auto* right_w = new QWidget();
        auto* right_l = new QVBoxLayout(right_w);
        right_l->setContentsMargins(0, 0, 0, 0);
        right_l->setSpacing(0);

        auto* plot_hdr = new PlotHeaderBar("INTERACTIVE BLOCK DIAGRAM CANVAS");
        plot_hdr->title_lbl->setToolTip("Drag Node: Move  |  Shift+Click / R-Click A → B: Wire  |  Scroll / +/-: Zoom  |  Drag Empty / R-Drag: Pan  |  Dbl-Click Wire: ±");
        auto* toggle_panel_btn = plot_hdr->toggle_btn;
        auto* fit_b            = plot_hdr->fit_btn;

        auto* svg_b = makeActionBtn("Export SVG", Theme::TEXT_PRIMARY, Theme::BG_PANEL_ALT);
        svg_b->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        plot_hdr->addControl(svg_b);
        right_l->addWidget(plot_hdr);

        canvas = new BlockDiagramCanvas();
        canvas->nodes = &nodes;
        canvas->edges = &edges;
        attachCanvasZoomShortcuts(this, canvas);
        right_l->addWidget(canvas, 1);

        auto* hint_bar = new QLabel("Drag Node: Move  •  Shift+Click / R-Click A → B: Wire  •  Dbl-Click Wire: ±  •  Scroll: Zoom  •  R-Drag: Pan");
        hint_bar->setWordWrap(true);
        hint_bar->setStyleSheet(QString(
            "QLabel { background-color: %1; color: %2; font-size: 10px; padding: 4px 10px; border: none; border-top: 1px solid %3; }"
        ).arg(Theme::BG_HEADER, Theme::TEXT_MUTED, Theme::BORDER_PANEL));
        right_l->addWidget(hint_bar);

        auto* left_scroll = wrapInLeftScroll(left_w, 300);
        configureMainSplitter(splitter, left_scroll, right_w);
        auto toggleInspector = [left_scroll, toggle_panel_btn]() {
            bool show = !left_scroll->isVisible();
            left_scroll->setVisible(show);
            toggle_panel_btn->setText(show ? "«" : "»");
        };
        connect(toggle_panel_btn, &QPushButton::clicked, this, toggleInspector);
        auto* sc_panel = new QShortcut(QKeySequence(QKeyCombination(Qt::ControlModifier, Qt::Key_B)), this);
        connect(sc_panel, &QShortcut::activated, this, toggleInspector);

        // Connections
        connect(fit_b, &QPushButton::clicked, this, [this]() { canvas->resetView(); });
        connect(svg_b, &QPushButton::clicked, this, [this]() {
            exportWidgetToSvg(canvas, "block_diagram.svg", true);
        });

        auto spawnOffsetPos = [this]() -> QPointF {
            QPointF c = canvas->viewportCenterWorld();
            double jitter = ((id_counter % 5) - 2) * 22.0;
            return QPointF(c.x() + jitter, c.y() - 40.0 + jitter * 0.6);
        };

        connect(b_blk, &QPushButton::clicked, this, [this, spawnOffsetPos]() {
            ++id_counter;
            std::string id = "G" + std::to_string(id_counter);
            QPointF pt = spawnOffsetPos();
            nodes.push_back({id, "BLOCK", id + "(s)", pt.x(), pt.y(), "1", "s + 2"});
            selectNode(id);
            solveAndRefresh();
        });
        connect(b_sum, &QPushButton::clicked, this, [this, spawnOffsetPos]() {
            ++id_counter;
            std::string id = "S" + std::to_string(id_counter);
            QPointF pt = spawnOffsetPos();
            nodes.push_back({id, "SUM", "Σ", pt.x(), pt.y()});
            selectNode(id);
            solveAndRefresh();
        });
        connect(b_br, &QPushButton::clicked, this, [this, spawnOffsetPos]() {
            ++id_counter;
            std::string id = "B" + std::to_string(id_counter);
            QPointF pt = spawnOffsetPos();
            nodes.push_back({id, "BRANCH", "•", pt.x(), pt.y()});
            selectNode(id);
            solveAndRefresh();
        });

        auto applyEdits = [this](bool force_solve = true) {
            if (updating_inspector) return;
            for (auto& n : nodes) {
                if (n.id == canvas->selected_node_id) {
                    std::string new_lbl = lbl_edit->text().toStdString();
                    bool changed = (new_lbl != n.label);
                    n.label = new_lbl;

                    if (n.kind == "BLOCK") {
                        try {
                            std::string norm_num = BlockDiagramAlgebraEngine::validateAndNormalizePoly(
                                num_edit->text().toStdString(), true);
                            std::string norm_den = BlockDiagramAlgebraEngine::validateAndNormalizePoly(
                                den_edit->text().toStdString(), false);

                            if (norm_num != n.num_str || norm_den != n.den_str) changed = true;
                            n.num_str = norm_num;
                            n.den_str = norm_den;

                            updating_inspector = true;
                            num_edit->setText(QString::fromStdString(norm_num));
                            den_edit->setText(QString::fromStdString(norm_den));
                            updating_inspector = false;
                        } catch (const std::exception& ex) {
                            setStatusBanner(QString("⚠ Polynomial error: %1").arg(ex.what()),
                                            Theme::BANNER_ERR_FG, Theme::BANNER_ERR_BD, true);
                            canvas->update();
                            return;
                        }
                    }
                    if (!force_solve && !changed) return;
                    break;
                }
            }
            solveAndRefresh();
        };
        connect(apply_b,  &QPushButton::clicked,       this, [applyEdits]() { applyEdits(true); });
        connect(lbl_edit, &QLineEdit::returnPressed,   this, [applyEdits]() { applyEdits(true); });
        connect(num_edit, &QLineEdit::returnPressed,   this, [applyEdits]() { applyEdits(true); });
        connect(den_edit, &QLineEdit::returnPressed,   this, [applyEdits]() { applyEdits(true); });
        connect(lbl_edit, &QLineEdit::editingFinished, this, [applyEdits]() { applyEdits(false); });
        connect(num_edit, &QLineEdit::editingFinished, this, [applyEdits]() { applyEdits(false); });
        connect(den_edit, &QLineEdit::editingFinished, this, [applyEdits]() { applyEdits(false); });

        connect(flip_b, &QPushButton::clicked, this, [this]() {
            for (auto& e : edges) {
                if (e.id == canvas->selected_edge_id) {
                    e.sign = -e.sign;
                    break;
                }
            }
            solveAndRefresh();
        });

        connect(rev_b, &QPushButton::clicked, this, [this]() {
            for (auto& e : edges) {
                if (e.id == canvas->selected_edge_id) {
                    std::string s_kind, d_kind;
                    for (const auto& n : nodes) {
                        if (n.id == e.src_id) s_kind = n.kind;
                        if (n.id == e.dst_id) d_kind = n.kind;
                    }
                    if (s_kind == "INPUT" || d_kind == "OUTPUT") {
                        setStatusBanner("⚠ Cannot reverse wire into INPUT R(s) or out of OUTPUT Y(s).",
                                        Theme::BANNER_WARN_FG, Theme::BANNER_WARN_BD, true);
                        return;
                    }
                    std::swap(e.src_id, e.dst_id);
                    break;
                }
            }
            solveAndRefresh();
        });

        auto deleteSelected = [this]() {
            if (!canvas->selected_edge_id.empty()) {
                edges.erase(std::remove_if(edges.begin(), edges.end(), [&](const DiagramEdge& e) {
                    return e.id == canvas->selected_edge_id;
                }), edges.end());
                canvas->selected_edge_id.clear();
                solveAndRefresh();
            } else if (!canvas->selected_node_id.empty()) {
                std::string nid = canvas->selected_node_id;
                if (nid == "R" || nid == "Y") return;
                nodes.erase(std::remove_if(nodes.begin(), nodes.end(), [&](const DiagramNode& n) {
                    return n.id == nid;
                }), nodes.end());
                edges.erase(std::remove_if(edges.begin(), edges.end(), [&](const DiagramEdge& e) {
                    return e.src_id == nid || e.dst_id == nid;
                }), edges.end());
                canvas->selected_node_id.clear();
                solveAndRefresh();
            }
        };
        connect(del_btn, &QPushButton::clicked, this, deleteSelected);

        for (auto key : {Qt::Key_Delete, Qt::Key_Backspace}) {
            auto* s = new QShortcut(QKeySequence(key), this);
            connect(s, &QShortcut::activated, this, [deleteSelected]() {
                if (!isUserTypingInField()) deleteSelected();
            });
        }

        connect(push_g_btn, &QPushButton::clicked, this, [this]() {
            if (last_sol.has_value() && onManualPush) {
                onManualPush(last_sol->poles_G, last_sol->zeros_G, last_sol->gain_G);
                setStatusBanner("✔ Exported Equivalent Open-Loop G_eq(s) to Tabs 1–6.",
                                Theme::BANNER_OK_FG, Theme::BANNER_OK_BD, true);
            }
        });
        connect(push_t_btn, &QPushButton::clicked, this, [this]() {
            if (last_sol.has_value() && onManualPush) {
                onManualPush(last_sol->poles_T, last_sol->zeros_T, last_sol->gain_T);
                setStatusBanner("✔ Exported Closed-Loop T(s) to Tabs 1–6.",
                                Theme::BANNER_OK_FG, Theme::BANNER_OK_BD, true);
            }
        });

        canvas->onNodeSelected = [this](const std::string& nid) { selectNode(nid); };
        canvas->onEdgeSelected = [this](const std::string& eid) { selectEdge(eid); };
        canvas->onTopologyModified = [this]() { solveAndRefresh(); };

        loadTemplate("cascade");
    }

    void selectNode(const std::string& nid) {
        canvas->selected_node_id = nid;
        canvas->selected_edge_id.clear();
        updating_inspector = true;
        for (const auto& n : nodes) {
            if (n.id == nid) {
                lbl_edit->setText(QString::fromStdString(n.label));
                num_edit->setText(QString::fromStdString(n.num_str));
                den_edit->setText(QString::fromStdString(n.den_str));
                bool is_blk = (n.kind == "BLOCK");
                num_edit->setEnabled(is_blk);
                den_edit->setEnabled(is_blk);
                break;
            }
        }
        updating_inspector = false;
        canvas->update();
    }

    void selectEdge(const std::string& eid) {
        canvas->selected_edge_id = eid;
        canvas->selected_node_id.clear();
        for (const auto& e : edges) {
            if (e.id == eid) {
                std::string s_lbl = e.src_id, d_lbl = e.dst_id;
                for (const auto& n : nodes) {
                    if (n.id == e.src_id) s_lbl = n.label;
                    if (n.id == e.dst_id) d_lbl = n.label;
                }
                setStatusBanner(
                    QString("Selected Wire: %1 → %2  [Sign: %3]  (Dbl-Click wire to flip ±, or click Reverse A⇄B)")
                        .arg(QString::fromStdString(s_lbl))
                        .arg(QString::fromStdString(d_lbl))
                        .arg(e.sign >= 0 ? "+" : "−"),
                    Theme::TEXT_PRIMARY, Theme::ACCENT_OPEN);
                break;
            }
        }
        canvas->update();
    }

    void loadTemplate(const std::string& key) {
        if (key == "unity") {
            nodes = {
                {"R", "INPUT", "R(s)", 70, 200}, {"S1", "SUM", "Σ1", 175, 200},
                {"G1", "BLOCK", "G1(s)", 335, 200, "s + 8", "s^2 + 2s + 2"},
                {"B1", "BRANCH", "•", 495, 200}, {"Y", "OUTPUT", "Y(s)", 610, 200}
            };
            edges = {
                {"E1", "R", "S1", +1}, {"E2", "S1", "G1", +1}, {"E3", "G1", "B1", +1},
                {"E4", "B1", "Y", +1}, {"E5", "B1", "S1", -1}
            };
        } else if (key == "nested") {
            nodes = {
                {"R", "INPUT", "R(s)", 55, 190}, {"S1", "SUM", "Σ1", 145, 190},
                {"G1", "BLOCK", "Gc(s)", 260, 190, "2", "1"}, {"S2", "SUM", "Σ2", 375, 190},
                {"G2", "BLOCK", "Gp(s)", 495, 190, "4", "s(s + 3)"}, {"B1", "BRANCH", "•", 615, 190},
                {"H1", "BLOCK", "H_in(s)", 495, 320, "0.5s", "1"}, {"Y", "OUTPUT", "Y(s)", 715, 190}
            };
            edges = {
                {"E1", "R", "S1", +1}, {"E2", "S1", "G1", +1}, {"E3", "G1", "S2", +1},
                {"E4", "S2", "G2", +1}, {"E5", "G2", "B1", +1}, {"E6", "B1", "Y", +1},
                {"E7", "B1", "H1", +1}, {"E8", "H1", "S2", -1}, {"E9", "B1", "S1", -1}
            };
        } else if (key == "parallel") {
            nodes = {
                {"R", "INPUT", "R(s)", 65, 200}, {"B_in", "BRANCH", "•", 150, 200},
                {"G1", "BLOCK", "G_ff(s)", 340, 110, "0.5", "s + 4"},
                {"G2", "BLOCK", "G_main(s)", 340, 250, "4", "s^2 + 2s + 4"},
                {"S1", "SUM", "Σ1", 525, 200}, {"Y", "OUTPUT", "Y(s)", 650, 200}
            };
            edges = {
                {"E1", "R", "B_in", +1}, {"E2", "B_in", "G1", +1}, {"E3", "B_in", "G2", +1},
                {"E4", "G1", "S1", +1}, {"E5", "G2", "S1", +1}, {"E6", "S1", "Y", +1}
            };
        } else {
            nodes = {
                {"R", "INPUT", "R(s)", 60, 185}, {"S1", "SUM", "Σ1", 160, 185},
                {"G1", "BLOCK", "G1(s)", 290, 185, "2", "s + 1"},
                {"G2", "BLOCK", "G2(s)", 455, 185, "s + 4", "s + 3"},
                {"B1", "BRANCH", "•", 590, 185},
                {"H1", "BLOCK", "H1(s)", 375, 320, "1", "s + 5"},
                {"Y", "OUTPUT", "Y(s)", 695, 185}
            };
            edges = {
                {"E1", "R", "S1", +1}, {"E2", "S1", "G1", +1}, {"E3", "G1", "G2", +1},
                {"E4", "G2", "B1", +1}, {"E5", "B1", "Y", +1}, {"E6", "B1", "H1", +1}, {"E7", "H1", "S1", -1}
            };
        }
        canvas->resetView();
        selectNode("G1");
        solveAndRefresh();
    }

    void solveAndRefresh() {
        try {
            auto sol = BlockDiagramAlgebraEngine::solveDiagram(nodes, edges);
            last_sol = sol;
            geq_math_w->setLatex(QString::fromStdString(sol.latex_G));
            ts_math_w->setLatex(QString::fromStdString(sol.latex_T));

            auto fmtVec = [](const std::vector<Complex>& v) {
                std::string s;
                for (size_t i = 0; i < v.size(); ++i) s += (i ? ", " : "") + PRECISION.fmtComplex(v[i]);
                return s.empty() ? "None" : s;
            };
            geq_pz_lbl->setText(QString("K_eq = %1  •  Poles: [%2]  •  Zeros: [%3]")
                .arg(QString::fromStdString(PRECISION.fmt(sol.gain_G)))
                .arg(QString::fromStdString(fmtVec(sol.poles_G)))
                .arg(QString::fromStdString(fmtVec(sol.zeros_G))));
            ts_pz_lbl->setText(QString("K_cl = %1  •  Poles: [%2]  •  Zeros: [%3]")
                .arg(QString::fromStdString(PRECISION.fmt(sol.gain_T)))
                .arg(QString::fromStdString(fmtVec(sol.poles_T)))
                .arg(QString::fromStdString(fmtVec(sol.zeros_T))));

            if (!sol.warning_msg.empty()) {
                setStatusBanner(QString::fromStdString("⚠ " + sol.warning_msg),
                                Theme::BANNER_WARN_FG, Theme::BANNER_WARN_BD, true);
            } else if (canvas->selected_edge_id.empty()) {
                setStatusBanner("Isolated Workspace: Changes here do not overwrite Tabs 1–6 until you click Export.",
                                Theme::TEXT_SECONDARY, Theme::BORDER_INPUT);
            }

            bool has_sym_k = BlockDiagramAlgebraEngine::containsSymbolK(*canvas->nodes);

            if (push_g_btn && push_t_btn) {
                push_g_btn->setEnabled(!has_sym_k);
                push_t_btn->setEnabled(!has_sym_k);

                if (has_sym_k) {
                    QString disabled_style = QString(
                        "QPushButton { background-color: %1; color: %2; border: 1px solid %3; border-radius: 2px; padding: 5px 10px; font-weight: bold; font-size: 11px; }"
                    ).arg(Theme::BG_INPUT, Theme::TEXT_MUTED, Theme::BORDER_INPUT);
                    push_g_btn->setStyleSheet(disabled_style);
                    push_t_btn->setStyleSheet(disabled_style);
                    push_g_btn->setText("Export Disabled (Contains Symbolic 'K')");
                    push_t_btn->setText("Export Disabled (Contains Symbolic 'K')");
                } else {
                    push_g_btn->setStyleSheet(QString(
                        "QPushButton { background-color: %1; color: #ffffff; border: 1px solid %1; border-radius: 2px; padding: 5px 10px; font-weight: bold; font-size: 11px; }"
                        "QPushButton:hover { border-color: %2; }"
                    ).arg(Theme::BG_KEY_ACCENT, Theme::TEXT_PRIMARY));
                    push_t_btn->setStyleSheet(QString(
                        "QPushButton { background-color: %1; color: %2; border: 1px solid %3; border-radius: 2px; padding: 5px 10px; font-weight: bold; font-size: 11px; }"
                        "QPushButton:hover { border-color: %4; }"
                    ).arg(Theme::BG_PANEL_ALT, Theme::TEXT_PRIMARY, Theme::BORDER_INPUT, Theme::BORDER_FOCUS));
                    push_g_btn->setText("Export G_eq(s) → Suite Plant");
                    push_t_btn->setText("Export Closed-Loop T(s) → Suite Plant");
                }
            }
        } catch (const std::exception& e) {
            last_sol = std::nullopt;
            geq_pz_lbl->setText(QString("⚠ Reduction Error: %1").arg(e.what()));
        }
        canvas->update();
    }
};