// MIT License
//
// Copyright (c) 2019 Ruhr University Bochum, Chair for Embedded Security. All Rights reserved.
// Copyright (c) 2019 Marc Fyrbiak, Sebastian Wallat, Max Hoffmann ("ORIGINAL AUTHORS"). All rights reserved.
// Copyright (c) 2021 Max Planck Institute for Security and Privacy. All Rights reserved.
// Copyright (c) 2021 Jörn Langheinrich, Julian Speith, Nils Albartus, René Walendy, Simon Klix ("ORIGINAL AUTHORS"). All Rights reserved.
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include "gui/module_context_menu/module_tree_clipboard.h"

#include "gui/gui_globals.h"
#include "gui/module_model/module_item.h"
#include "gui/module_model/module_model.h"
#include "gui/module_model/module_proxy_model.h"
#include "hal_core/netlist/grouping.h"
#include "netlist_test_utils.h"

#include "gtest/gtest.h"
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <memory>

namespace hal
{
    /**
     * The formatting functions of ModuleTreeClipboard read nothing but the rows of an item model. Most tests below
     * therefore feed them a QStandardItemModel that has the three columns and the kind role of a ModuleModel, which
     * needs neither a netlist nor an application object. The clipboard itself is not touched.
     */
    class ModuleTreeClipboardTest : public ::testing::Test
    {
    protected:
        using Type  = ModuleItem::TreeItemType;
        using Scope = ModuleTreeClipboard::Scope;

        virtual void SetUp()
        {
            NO_COUT_BLOCK;
            test_utils::init_log_channels();

            mPreviousNetlist = gNetlist;
        }

        virtual void TearDown()
        {
            gNetlist = mPreviousNetlist;
        }

        /**
         * Appends a row with name, ID and type to a parent item, without a kind.
         */
        static QStandardItem* appendRowWithoutKind(QStandardItem* parent, const QString& name, int id, const QString& type)
        {
            QList<QStandardItem*> row;
            row << new QStandardItem(name) << new QStandardItem(QString::number(id)) << new QStandardItem(type);
            parent->appendRow(row);
            return row.at(0);
        }

        /**
         * Appends a row as a ModuleModel provides it to a parent item.
         */
        static QStandardItem* appendRow(QStandardItem* parent, Type kind, const QString& name, int id, const QString& type = QString())
        {
            QStandardItem* item = appendRowWithoutKind(parent, name, id, type);
            item->setData(static_cast<int>(kind), ModuleModel::sTreeItemTypeRole);
            return item;
        }

        /**
         * Builds the tree
         *
         *   top_module
         *     alu
         *       and_0
         *       carry
         */
        static void fillWithNestedTree(QStandardItemModel& model)
        {
            QStandardItem* top = appendRow(model.invisibleRootItem(), Type::Module, "top_module", 1, "top");
            QStandardItem* alu = appendRow(top, Type::Module, "alu", 2, "ALU");
            appendRow(alu, Type::Gate, "and_0", 5, "AND2");
            appendRow(alu, Type::Net, "carry", 9);
        }

        static std::string text(const QAbstractItemModel& model, const QModelIndex& index = QModelIndex(), Scope scope = Scope::Children)
        {
            return ModuleTreeClipboard::toText(&model, index, scope).toStdString();
        }

        static std::string html(const QAbstractItemModel& model, const QModelIndex& index = QModelIndex(), Scope scope = Scope::Children)
        {
            return ModuleTreeClipboard::toHtml(&model, index, scope).toStdString();
        }

        /**
         * Creates a ModuleModel. Its constructor connects to the netlist relay, which does not exist here, so the
         * warnings about these connections are suppressed while it runs, and only then.
         */
        static std::unique_ptr<ModuleModel> createModuleModel()
        {
            sFilterBeforeModuleModel = QLoggingCategory::installFilter(suppressConnectWarnings);

            std::unique_ptr<ModuleModel> model = std::make_unique<ModuleModel>();

            QLoggingCategory::installFilter(sFilterBeforeModuleModel);
            return model;
        }

        /**
         * Logging category filter that applies the filter installed before and then disables the warnings about
         * failed signal/slot connections.
         */
        static void suppressConnectWarnings(QLoggingCategory* category)
        {
            if (sFilterBeforeModuleModel)
            {
                sFilterBeforeModuleModel(category);
            }
            if (qstrcmp(category->categoryName(), "qt.core.qobject.connect") == 0)
            {
                category->setEnabled(QtWarningMsg, false);
            }
        }

        static inline QLoggingCategory::CategoryFilter sFilterBeforeModuleModel = nullptr;

        Netlist* mPreviousNetlist = nullptr;
    };

    // clang-format mistakes the TEST_START / TEST_END macros for an initializer list and flattens the test bodies
    // clang-format off

    /**
     * Test a model that holds nothing and a model that holds a single row.
     *
     * Functions: ModuleTreeClipboard::toText, ModuleTreeClipboard::toHtml
     */
    TEST_F(ModuleTreeClipboardTest, check_empty_model_and_single_root)
    {
        TEST_START
        {
            QStandardItemModel model;
            EXPECT_EQ(text(model), "");
            EXPECT_EQ(html(model), "");
        }
        {
            QStandardItemModel model;
            appendRow(model.invisibleRootItem(), Type::Module, "top_module", 1, "top");

            EXPECT_EQ(text(model), "module top_module (id 1, type top)\n");
            EXPECT_EQ(html(model),
                      "<ul class=\"hal-module-tree\">\n"
                      "  <li class=\"module\">module top_module (id 1, type top)</li>\n"
                      "</ul>\n");
        }
        TEST_END
    }

    /**
     * Test a tree with modules, a gate and a net on three levels.
     *
     * Functions: ModuleTreeClipboard::toText, ModuleTreeClipboard::toHtml, ModuleTreeClipboard::toString
     */
    TEST_F(ModuleTreeClipboardTest, check_nested_tree)
    {
        TEST_START
        {
            QStandardItemModel model;
            fillWithNestedTree(model);

            std::string expectedText = "module top_module (id 1, type top)\n"
                                       "└── module alu (id 2, type ALU)\n"
                                       "    ├── gate and_0 (id 5, type AND2)\n"
                                       "    └── net carry (id 9)\n";
            std::string expectedHtml = "<ul class=\"hal-module-tree\">\n"
                                       "  <li class=\"module\">module top_module (id 1, type top)\n"
                                       "    <ul>\n"
                                       "      <li class=\"module\">module alu (id 2, type ALU)\n"
                                       "        <ul>\n"
                                       "          <li class=\"gate\">gate and_0 (id 5, type AND2)</li>\n"
                                       "          <li class=\"net\">net carry (id 9)</li>\n"
                                       "        </ul>\n"
                                       "      </li>\n"
                                       "    </ul>\n"
                                       "  </li>\n"
                                       "</ul>\n";
            EXPECT_EQ(text(model), expectedText);
            EXPECT_EQ(html(model), expectedHtml);

            EXPECT_EQ(ModuleTreeClipboard::toString(&model, QModelIndex(), Scope::Children, ModuleTreeClipboard::Format::Text).toStdString(), expectedText);
            EXPECT_EQ(ModuleTreeClipboard::toString(&model, QModelIndex(), Scope::Children, ModuleTreeClipboard::Format::Html).toStdString(), expectedHtml);
        }
        TEST_END
    }

    /**
     * Test that several rows at the top level follow each other without indentation, in the order of the model.
     *
     * Functions: ModuleTreeClipboard::toText, ModuleTreeClipboard::toHtml
     */
    TEST_F(ModuleTreeClipboardTest, check_forest)
    {
        TEST_START
        {
            QStandardItemModel model;
            QStandardItem* first = appendRow(model.invisibleRootItem(), Type::Module, "first", 2, "A");
            appendRow(first, Type::Gate, "inv_0", 4, "INV");
            appendRow(model.invisibleRootItem(), Type::Gate, "buf_0", 7, "BUF");
            appendRow(model.invisibleRootItem(), Type::Net, "clk", 3);

            EXPECT_EQ(text(model),
                      "module first (id 2, type A)\n"
                      "└── gate inv_0 (id 4, type INV)\n"
                      "gate buf_0 (id 7, type BUF)\n"
                      "net clk (id 3)\n");
            EXPECT_EQ(html(model),
                      "<ul class=\"hal-module-tree\">\n"
                      "  <li class=\"module\">module first (id 2, type A)\n"
                      "    <ul>\n"
                      "      <li class=\"gate\">gate inv_0 (id 4, type INV)</li>\n"
                      "    </ul>\n"
                      "  </li>\n"
                      "  <li class=\"gate\">gate buf_0 (id 7, type BUF)</li>\n"
                      "  <li class=\"net\">net clk (id 3)</li>\n"
                      "</ul>\n");
        }
        TEST_END
    }

    /**
     * Test that a net never shows a type and that a module or gate without a type shows none either.
     *
     * Functions: ModuleTreeClipboard::toText, ModuleTreeClipboard::toHtml
     */
    TEST_F(ModuleTreeClipboardTest, check_rows_without_type)
    {
        TEST_START
        {
            QStandardItemModel model;
            appendRow(model.invisibleRootItem(), Type::Net, "net_with_text_in_type_column", 1, "ignored");
            appendRow(model.invisibleRootItem(), Type::Module, "untyped_module", 2, "");
            appendRow(model.invisibleRootItem(), Type::Gate, "untyped_gate", 3, "");

            EXPECT_EQ(text(model),
                      "net net_with_text_in_type_column (id 1)\n"
                      "module untyped_module (id 2)\n"
                      "gate untyped_gate (id 3)\n");
            EXPECT_EQ(html(model),
                      "<ul class=\"hal-module-tree\">\n"
                      "  <li class=\"net\">net net_with_text_in_type_column (id 1)</li>\n"
                      "  <li class=\"module\">module untyped_module (id 2)</li>\n"
                      "  <li class=\"gate\">gate untyped_gate (id 3)</li>\n"
                      "</ul>\n");
        }
        TEST_END
    }

    /**
     * Test the branch lines in front of rows that are the last child and of rows that are not, over three levels.
     *
     * Functions: ModuleTreeClipboard::toText
     */
    TEST_F(ModuleTreeClipboardTest, check_branch_lines)
    {
        TEST_START
        {
            QStandardItemModel model;
            QStandardItem* root = appendRow(model.invisibleRootItem(), Type::Module, "root", 1);
            QStandardItem* a    = appendRow(root, Type::Module, "a", 2);
            QStandardItem* a1   = appendRow(a, Type::Module, "a1", 3);
            appendRow(a1, Type::Gate, "a1x", 4, "X");
            appendRow(a1, Type::Gate, "a1y", 5, "X");
            QStandardItem* a2 = appendRow(a, Type::Module, "a2", 6);
            appendRow(a2, Type::Gate, "a2x", 7, "X");
            QStandardItem* b = appendRow(root, Type::Module, "b", 8);
            appendRow(b, Type::Gate, "b1", 9, "X");
            appendRow(b, Type::Net, "b2", 10);

            EXPECT_EQ(text(model),
                      "module root (id 1)\n"
                      "├── module a (id 2)\n"
                      "│   ├── module a1 (id 3)\n"
                      "│   │   ├── gate a1x (id 4, type X)\n"
                      "│   │   └── gate a1y (id 5, type X)\n"
                      "│   └── module a2 (id 6)\n"
                      "│       └── gate a2x (id 7, type X)\n"
                      "└── module b (id 8)\n"
                      "    ├── gate b1 (id 9, type X)\n"
                      "    └── net b2 (id 10)\n");
        }
        TEST_END
    }

    /**
     * Test names and types as an untrusted netlist may hold them: characters with a meaning in HTML are escaped in
     * HTML only, control characters become spaces in both formats, other characters are kept.
     *
     * Functions: ModuleTreeClipboard::toText, ModuleTreeClipboard::toHtml
     */
    TEST_F(ModuleTreeClipboardTest, check_special_characters)
    {
        TEST_START
        {
            QStandardItemModel model;
            QString name       = QString::fromUtf8("a<b>&\"c'\nd\te\x7f\xc3\xbc");
            QString type       = QString::fromUtf8("<T&\r\n>");
            QStandardItem* top = appendRow(model.invisibleRootItem(), Type::Module, name, 1, type);
            appendRow(top, Type::Net, QString::fromUtf8("n\n<1>"), 2);

            EXPECT_EQ(text(model),
                      "module a<b>&\"c' d e \xc3\xbc (id 1, type <T&  >)\n"
                      "└── net n <1> (id 2)\n");
            EXPECT_EQ(html(model),
                      "<ul class=\"hal-module-tree\">\n"
                      "  <li class=\"module\">module a&lt;b&gt;&amp;&quot;c' d e \xc3\xbc (id 1, type &lt;T&amp;  &gt;)\n"
                      "    <ul>\n"
                      "      <li class=\"net\">net n &lt;1&gt; (id 2)</li>\n"
                      "    </ul>\n"
                      "  </li>\n"
                      "</ul>\n");
        }
        TEST_END
    }

    /**
     * Test the two scopes relative to an index that is not the top of the model: the subtree of a row, which is what
     * a right-click on a module copies, and the children of a row, which is what a view with a hidden root shows.
     *
     * Functions: ModuleTreeClipboard::toText, ModuleTreeClipboard::toHtml
     */
    TEST_F(ModuleTreeClipboardTest, check_subtree_and_children_of_index)
    {
        TEST_START
        {
            QStandardItemModel model;
            fillWithNestedTree(model);
            QModelIndex top = model.index(0, 0);
            QModelIndex alu = model.index(0, 0, top);

            // subtree of a row, the row itself becomes the root
            EXPECT_EQ(text(model, alu, Scope::Subtree),
                      "module alu (id 2, type ALU)\n"
                      "├── gate and_0 (id 5, type AND2)\n"
                      "└── net carry (id 9)\n");
            EXPECT_EQ(html(model, alu, Scope::Subtree),
                      "<ul class=\"hal-module-tree\">\n"
                      "  <li class=\"module\">module alu (id 2, type ALU)\n"
                      "    <ul>\n"
                      "      <li class=\"gate\">gate and_0 (id 5, type AND2)</li>\n"
                      "      <li class=\"net\">net carry (id 9)</li>\n"
                      "    </ul>\n"
                      "  </li>\n"
                      "</ul>\n");

            // an index of another column stands for its row
            EXPECT_EQ(text(model, alu.siblingAtColumn(2), Scope::Subtree), text(model, alu, Scope::Subtree));

            // a row without children
            EXPECT_EQ(text(model, model.index(1, 0, alu), Scope::Subtree), "net carry (id 9)\n");

            // children of a row, the row itself is left out
            EXPECT_EQ(text(model, alu, Scope::Children),
                      "gate and_0 (id 5, type AND2)\n"
                      "net carry (id 9)\n");
            EXPECT_EQ(html(model, alu, Scope::Children),
                      "<ul class=\"hal-module-tree\">\n"
                      "  <li class=\"gate\">gate and_0 (id 5, type AND2)</li>\n"
                      "  <li class=\"net\">net carry (id 9)</li>\n"
                      "</ul>\n");
            EXPECT_EQ(text(model, top, Scope::Children),
                      "module alu (id 2, type ALU)\n"
                      "├── gate and_0 (id 5, type AND2)\n"
                      "└── net carry (id 9)\n");

            // there is no row to start from
            EXPECT_EQ(text(model, QModelIndex(), Scope::Subtree), "");
            EXPECT_EQ(html(model, QModelIndex(), Scope::Subtree), "");

            // an index of another model is not followed
            QStandardItemModel otherModel;
            fillWithNestedTree(otherModel);
            EXPECT_EQ(text(model, otherModel.index(0, 0), Scope::Subtree), "");
        }
        TEST_END
    }

    /**
     * Test that the tree is copied as a proxy model presents it: a row the proxy filters out is absent together
     * with the rows below it, and the rows come in the sort order of the proxy.
     *
     * Functions: ModuleTreeClipboard::toText, ModuleTreeClipboard::toHtml
     */
    TEST_F(ModuleTreeClipboardTest, check_proxy_filter_and_sort_order)
    {
        TEST_START
        {
            QStandardItemModel model;
            QStandardItem* top = appendRow(model.invisibleRootItem(), Type::Module, "top_module", 1);
            appendRow(top, Type::Gate, "b_gate", 2, "BUF");
            QStandardItem* hidden = appendRow(top, Type::Module, "hidden_module", 3);
            appendRow(hidden, Type::Gate, "d_gate_below_hidden", 4, "BUF");
            appendRow(top, Type::Gate, "a_gate", 5, "BUF");
            appendRow(top, Type::Gate, "c_gate", 6, "BUF");

            QSortFilterProxyModel proxy;
            proxy.setSourceModel(&model);
            proxy.setFilterKeyColumn(0);
            proxy.setFilterRegularExpression(QRegularExpression("^(?!hidden)"));
            proxy.sort(0, Qt::DescendingOrder);

            EXPECT_EQ(text(proxy),
                      "module top_module (id 1)\n"
                      "├── gate c_gate (id 6, type BUF)\n"
                      "├── gate b_gate (id 2, type BUF)\n"
                      "└── gate a_gate (id 5, type BUF)\n");
            EXPECT_EQ(html(proxy),
                      "<ul class=\"hal-module-tree\">\n"
                      "  <li class=\"module\">module top_module (id 1)\n"
                      "    <ul>\n"
                      "      <li class=\"gate\">gate c_gate (id 6, type BUF)</li>\n"
                      "      <li class=\"gate\">gate b_gate (id 2, type BUF)</li>\n"
                      "      <li class=\"gate\">gate a_gate (id 5, type BUF)</li>\n"
                      "    </ul>\n"
                      "  </li>\n"
                      "</ul>\n");

            // subtree of a proxy index
            QModelIndex proxyTop = proxy.index(0, 0);
            EXPECT_EQ(text(proxy, proxy.index(1, 0, proxyTop), Scope::Subtree), "gate b_gate (id 2, type BUF)\n");
        }
        TEST_END
    }

    /**
     * Test that a row without a valid kind is left out together with the rows below it, and that the row before it
     * gets the branch line of a last child if no other row follows.
     *
     * Functions: ModuleTreeClipboard::toText, ModuleTreeClipboard::toHtml
     */
    TEST_F(ModuleTreeClipboardTest, check_rows_without_kind)
    {
        TEST_START
        {
            QStandardItemModel model;
            QStandardItem* top = appendRow(model.invisibleRootItem(), Type::Module, "top_module", 1);
            appendRow(top, Type::Gate, "gate_0", 2, "BUF");
            QStandardItem* noKind = appendRowWithoutKind(top, "no_kind", 3, "X");
            appendRow(noKind, Type::Gate, "below_no_kind", 4, "BUF");
            QStandardItem* unknownKind = appendRowWithoutKind(top, "unknown_kind", 5, "X");
            unknownKind->setData(3, ModuleModel::sTreeItemTypeRole);
            QStandardItem* textAsKind = appendRowWithoutKind(top, "text_as_kind", 6, "X");
            textAsKind->setData("module", ModuleModel::sTreeItemTypeRole);
            appendRowWithoutKind(model.invisibleRootItem(), "no_kind_at_top", 7, "X");

            EXPECT_EQ(text(model),
                      "module top_module (id 1)\n"
                      "└── gate gate_0 (id 2, type BUF)\n");
            EXPECT_EQ(html(model),
                      "<ul class=\"hal-module-tree\">\n"
                      "  <li class=\"module\">module top_module (id 1)\n"
                      "    <ul>\n"
                      "      <li class=\"gate\">gate gate_0 (id 2, type BUF)</li>\n"
                      "    </ul>\n"
                      "  </li>\n"
                      "</ul>\n");

            // a row without a kind is no root either
            EXPECT_EQ(text(model, model.index(1, 0, model.index(0, 0)), Scope::Subtree), "");
            EXPECT_EQ(html(model, model.index(1, 0, model.index(0, 0)), Scope::Subtree), "");
            EXPECT_EQ(text(model, model.index(1, 0), Scope::Subtree), "");
        }
        TEST_END
    }

    /**
     * Test that a module hierarchy of 1000 levels is formatted.
     *
     * Functions: ModuleTreeClipboard::toText, ModuleTreeClipboard::toHtml
     */
    TEST_F(ModuleTreeClipboardTest, check_deep_nesting)
    {
        TEST_START
        {
            const int levels = 1000;
            QStandardItemModel model;
            QStandardItem* parent = model.invisibleRootItem();
            for (int level = 0; level < levels; level++)
            {
                parent = appendRow(parent, Type::Module, QString("level_%1").arg(level), level + 1);
            }

            QString formattedText = ModuleTreeClipboard::toText(&model, QModelIndex(), Scope::Children);
            QStringList lines     = formattedText.split("\n");
            // the text ends with a line break, so the last entry is empty
            ASSERT_EQ(lines.size(), levels + 1);
            EXPECT_EQ(lines.at(0).toStdString(), "module level_0 (id 1)");
            EXPECT_EQ(lines.at(1).toStdString(), "└── module level_1 (id 2)");
            EXPECT_EQ(lines.at(levels - 1), QString(4 * (levels - 2), ' ') + QString::fromUtf8("└── module level_999 (id 1000)"));
            EXPECT_TRUE(lines.at(levels).isEmpty());

            QString formattedHtml = ModuleTreeClipboard::toHtml(&model, QModelIndex(), Scope::Children);
            EXPECT_EQ(formattedHtml.count("<li class=\"module\">"), levels);
            EXPECT_EQ(formattedHtml.count("</li>"), levels);
            EXPECT_EQ(formattedHtml.count("</ul>"), levels);
            EXPECT_TRUE(formattedHtml.contains(QString(4 * (levels - 1) + 2, ' ') + "<li class=\"module\">module level_999 (id 1000)</li>\n"));
        }
        TEST_END
    }

    /**
     * Test the formatting on a ModuleModel behind a ModuleProxyModel, as the modules widget has it: the model
     * provides the kind of its items, and gates and nets are copied only while the proxy shows them.
     *
     * Functions: ModuleModel::data, ModuleTreeClipboard::toText, ModuleTreeClipboard::toHtml
     */
    TEST_F(ModuleTreeClipboardTest, check_module_model_behind_proxy)
    {
        TEST_START
        {
            std::unique_ptr<Netlist> nl = test_utils::create_empty_netlist();
            ASSERT_NE(nl, nullptr);
            const GateLibrary* gl = nl->get_gate_library();
            gNetlist              = nl.get();

            Gate* gateTop = nl->create_gate(gl->get_gate_type_by_name("BUF"), "g_top");
            Gate* gateIn  = nl->create_gate(gl->get_gate_type_by_name("BUF"), "g_in");
            Gate* gateOut = nl->create_gate(gl->get_gate_type_by_name("BUF"), "g_out");
            Module* sub   = nl->create_module("sub", nl->get_top_module(), {gateIn, gateOut});
            ASSERT_NE(sub, nullptr);
            sub->set_type("SUB<TYPE>");
            test_utils::connect(nl.get(), gateTop, "O", gateIn, "I", "outer");
            test_utils::connect(nl.get(), gateIn, "O", gateOut, "I", "inner");

            {
                std::unique_ptr<ModuleModel> moduleModel = createModuleModel();
                ModuleModel& model                       = *moduleModel;
                ModuleProxyModel proxy;
                proxy.setSourceModel(&model);
                proxy.sort(0, Qt::AscendingOrder);
                model.populateTree({nl->get_top_module()->get_id()});

                QModelIndex top = model.index(0, 0);
                ASSERT_TRUE(top.isValid());
                EXPECT_EQ(top.data(ModuleModel::sTreeItemTypeRole).toInt(), static_cast<int>(Type::Module));
                // the role the selection tree proxy reads as a flag stays unused
                EXPECT_FALSE(top.data(Qt::UserRole).isValid());
                // the proxy passes the role on
                EXPECT_EQ(proxy.index(0, 0).data(ModuleModel::sTreeItemTypeRole).toInt(), static_cast<int>(Type::Module));

                // gates and nets are hidden by default
                EXPECT_EQ(text(proxy),
                          "module top_module (id 1)\n"
                          "└── module sub (id 2, type SUB<TYPE>)\n");

                // show gates
                EXPECT_FALSE(proxy.toggleFilterGates());
                EXPECT_EQ(text(proxy),
                          "module top_module (id 1)\n"
                          "├── module sub (id 2, type SUB<TYPE>)\n"
                          "│   ├── gate g_in (id 2, type BUF)\n"
                          "│   └── gate g_out (id 3, type BUF)\n"
                          "└── gate g_top (id 1, type BUF)\n");

                // show nets as well
                EXPECT_FALSE(proxy.toggleFilterNets());
                EXPECT_EQ(text(proxy),
                          "module top_module (id 1)\n"
                          "├── module sub (id 2, type SUB<TYPE>)\n"
                          "│   ├── gate g_in (id 2, type BUF)\n"
                          "│   ├── gate g_out (id 3, type BUF)\n"
                          "│   └── net inner (id 2)\n"
                          "├── gate g_top (id 1, type BUF)\n"
                          "└── net outer (id 1)\n");

                // hide gates again, nets stay
                EXPECT_TRUE(proxy.toggleFilterGates());
                EXPECT_EQ(text(proxy),
                          "module top_module (id 1)\n"
                          "├── module sub (id 2, type SUB<TYPE>)\n"
                          "│   └── net inner (id 2)\n"
                          "└── net outer (id 1)\n");
                EXPECT_EQ(html(proxy),
                          "<ul class=\"hal-module-tree\">\n"
                          "  <li class=\"module\">module top_module (id 1)\n"
                          "    <ul>\n"
                          "      <li class=\"module\">module sub (id 2, type SUB&lt;TYPE&gt;)\n"
                          "        <ul>\n"
                          "          <li class=\"net\">net inner (id 2)</li>\n"
                          "        </ul>\n"
                          "      </li>\n"
                          "      <li class=\"net\">net outer (id 1)</li>\n"
                          "    </ul>\n"
                          "  </li>\n"
                          "</ul>\n");

                // the subtree of the submodule, as copied by a right-click on it
                QModelIndex proxySub = proxy.index(0, 0, proxy.index(0, 0));
                EXPECT_EQ(text(proxy, proxySub, Scope::Subtree),
                          "module sub (id 2, type SUB<TYPE>)\n"
                          "└── net inner (id 2)\n");
            }
        }
        TEST_END
    }

    /**
     * Test that a ModuleModel takes the content of a grouping: its modules with everything below them, its gates and
     * its nets, and nothing if the grouping does not exist.
     *
     * Functions: ModuleModel::populateFromGrouping
     */
    TEST_F(ModuleTreeClipboardTest, check_populate_from_grouping)
    {
        TEST_START
        {
            std::unique_ptr<Netlist> nl = test_utils::create_empty_netlist();
            ASSERT_NE(nl, nullptr);
            const GateLibrary* gl = nl->get_gate_library();
            gNetlist              = nl.get();

            Gate* gateTop = nl->create_gate(gl->get_gate_type_by_name("BUF"), "g_top");
            Gate* gateIn  = nl->create_gate(gl->get_gate_type_by_name("BUF"), "g_in");
            Gate* gateOut = nl->create_gate(gl->get_gate_type_by_name("BUF"), "g_out");
            Module* sub   = nl->create_module("sub", nl->get_top_module(), {gateIn, gateOut});
            ASSERT_NE(sub, nullptr);
            Net* outer = test_utils::connect(nl.get(), gateTop, "O", gateIn, "I", "outer");
            test_utils::connect(nl.get(), gateIn, "O", gateOut, "I", "inner");
            ASSERT_NE(outer, nullptr);

            Grouping* grouping = nl->create_grouping("grouping");
            ASSERT_NE(grouping, nullptr);
            ASSERT_TRUE(grouping->assign_module(sub));
            ASSERT_TRUE(grouping->assign_gate(gateTop));
            ASSERT_TRUE(grouping->assign_net(outer));

            Grouping* emptyGrouping = nl->create_grouping("empty grouping");
            ASSERT_NE(emptyGrouping, nullptr);

            {
                std::unique_ptr<ModuleModel> moduleModel = createModuleModel();
                ModuleModel& model                       = *moduleModel;
                model.populateFromGrouping(grouping->get_id());
                EXPECT_EQ(text(model),
                          "module sub (id 2)\n"
                          "├── gate g_in (id 2, type BUF)\n"
                          "├── gate g_out (id 3, type BUF)\n"
                          "└── net inner (id 2)\n"
                          "gate g_top (id 1, type BUF)\n"
                          "net outer (id 1)\n");

                model.populateFromGrouping(emptyGrouping->get_id());
                EXPECT_EQ(model.rowCount(), 0);
                EXPECT_EQ(text(model), "");

                // repopulate, then ask for a grouping that does not exist
                model.populateFromGrouping(grouping->get_id());
                EXPECT_EQ(model.rowCount(), 3);
                model.populateFromGrouping(grouping->get_id() + emptyGrouping->get_id() + 1);
                EXPECT_EQ(model.rowCount(), 0);
                EXPECT_EQ(html(model), "");
            }
        }
        TEST_END
    }

    /**
     * Test several groupings as the Groupings toolbar copies them: every grouping is a top level row with its content
     * below it, an empty grouping is a row of its own, the name is treated like the name of a netlist element.
     *
     * Functions: ModuleTreeClipboard::groupingToString, ModuleTreeClipboard::wrapGroupings
     */
    TEST_F(ModuleTreeClipboardTest, check_groupings)
    {
        TEST_START
        {
            using Format = ModuleTreeClipboard::Format;

            EXPECT_EQ(ModuleTreeClipboard::wrapGroupings(QString(), Format::Text).toStdString(), "");
            EXPECT_EQ(ModuleTreeClipboard::wrapGroupings(QString(), Format::Html).toStdString(), "");

            QStandardItemModel nestedContent;
            fillWithNestedTree(nestedContent);
            QStandardItemModel emptyContent;
            QStandardItemModel gateContent;
            appendRow(gateContent.invisibleRootItem(), Type::Gate, "in_0", 3, "BUF");

            std::string expectedText = "grouping alu <core>  (id 7)\n"
                                       "└── module top_module (id 1, type top)\n"
                                       "    └── module alu (id 2, type ALU)\n"
                                       "        ├── gate and_0 (id 5, type AND2)\n"
                                       "        └── net carry (id 9)\n"
                                       "grouping empty (id 8)\n"
                                       "grouping inputs (id 9)\n"
                                       "└── gate in_0 (id 3, type BUF)\n";
            std::string expectedHtml = "<ul class=\"hal-module-tree\">\n"
                                       "  <li class=\"grouping\">grouping alu &lt;core&gt;  (id 7)\n"
                                       "    <ul>\n"
                                       "      <li class=\"module\">module top_module (id 1, type top)\n"
                                       "        <ul>\n"
                                       "          <li class=\"module\">module alu (id 2, type ALU)\n"
                                       "            <ul>\n"
                                       "              <li class=\"gate\">gate and_0 (id 5, type AND2)</li>\n"
                                       "              <li class=\"net\">net carry (id 9)</li>\n"
                                       "            </ul>\n"
                                       "          </li>\n"
                                       "        </ul>\n"
                                       "      </li>\n"
                                       "    </ul>\n"
                                       "  </li>\n"
                                       "  <li class=\"grouping\">grouping empty (id 8)</li>\n"
                                       "  <li class=\"grouping\">grouping inputs (id 9)\n"
                                       "    <ul>\n"
                                       "      <li class=\"gate\">gate in_0 (id 3, type BUF)</li>\n"
                                       "    </ul>\n"
                                       "  </li>\n"
                                       "</ul>\n";

            for (Format format : {Format::Text, Format::Html})
            {
                QString groupings;
                groupings += ModuleTreeClipboard::groupingToString(7, QString::fromUtf8("alu <core>\n"), &nestedContent, format);
                groupings += ModuleTreeClipboard::groupingToString(8, "empty", &emptyContent, format);
                groupings += ModuleTreeClipboard::groupingToString(9, "inputs", &gateContent, format);

                std::string expected = (format == Format::Text) ? expectedText : expectedHtml;
                EXPECT_EQ(ModuleTreeClipboard::wrapGroupings(groupings, format).toStdString(), expected);
            }

            // a grouping without a content model is formatted like an empty one
            EXPECT_EQ(ModuleTreeClipboard::groupingToString(8, "empty", nullptr, Format::Text).toStdString(), "grouping empty (id 8)\n");
            EXPECT_EQ(ModuleTreeClipboard::groupingToString(8, "empty", nullptr, Format::Html).toStdString(), "  <li class=\"grouping\">grouping empty (id 8)</li>\n");
        }
        TEST_END
    }

// clang-format on
}    // namespace hal
