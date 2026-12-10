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

#include "gui/module_model/module_item.h"
#include "gui/module_model/module_model.h"

#include <QAbstractItemModel>
#include <QApplication>
#include <QClipboard>
#include <QMenu>
#include <QMimeData>
#include <optional>

namespace hal
{
    namespace
    {
        /**
         * A row of the model that is part of the formatted tree.
         */
        struct TreeRow
        {
            QModelIndex index;                ///< the index of the row in column 0
            ModuleItem::TreeItemType kind;    ///< the kind of the element in the row
        };

        /**
         * Reads the kind of the element in a row.
         *
         * @param index - The index of the row in column 0.
         * @returns the kind, nothing if the row has no valid kind.
         */
        std::optional<ModuleItem::TreeItemType> kindOfRow(const QModelIndex& index)
        {
            QVariant itemType = index.data(ModuleModel::sTreeItemTypeRole);
            bool isNumber     = false;
            int typeValue     = itemType.toInt(&isNumber);
            if (!itemType.isValid() || !isNumber)
            {
                return std::nullopt;
            }

            switch (typeValue)
            {
                case static_cast<int>(ModuleItem::TreeItemType::Module):
                case static_cast<int>(ModuleItem::TreeItemType::Gate):
                case static_cast<int>(ModuleItem::TreeItemType::Net):
                    return static_cast<ModuleItem::TreeItemType>(typeValue);
                default:
                    return std::nullopt;
            }
        }

        /**
         * Returns the word for a kind of element, used in the label of a row and as class of its HTML list item.
         *
         * @param kind - The kind of the element.
         * @returns the word.
         */
        QString kindName(ModuleItem::TreeItemType kind)
        {
            switch (kind)
            {
                case ModuleItem::TreeItemType::Module:
                    return "module";
                case ModuleItem::TreeItemType::Gate:
                    return "gate";
                case ModuleItem::TreeItemType::Net:
                    return "net";
            }
            return QString();
        }

        /**
         * Collects the rows below a parent that have a valid kind, in the order of the model.
         *
         * @param model - The model to read from.
         * @param parent - The parent of the rows, an invalid index for the top level of the model.
         * @returns the rows.
         */
        QList<TreeRow> validChildren(const QAbstractItemModel* model, const QModelIndex& parent)
        {
            QList<TreeRow> children;
            int rows = model->rowCount(parent);
            for (int row = 0; row < rows; row++)
            {
                QModelIndex child                            = model->index(row, 0, parent);
                std::optional<ModuleItem::TreeItemType> kind = kindOfRow(child);
                if (child.isValid() && kind.has_value())
                {
                    children.append({child, kind.value()});
                }
            }
            return children;
        }

        /**
         * Determines the rows that are at the top level of the formatted tree.
         *
         * @param model - The model to read from.
         * @param index - The index the scope refers to.
         * @param scope - The part of the model to format.
         * @returns the rows.
         */
        QList<TreeRow> topLevelRows(const QAbstractItemModel* model, const QModelIndex& index, ModuleTreeClipboard::Scope scope)
        {
            if (!model || (index.isValid() && index.model() != model))
            {
                return QList<TreeRow>();
            }

            // rows hang below the index of their parent in column 0
            QModelIndex firstColumn = index.siblingAtColumn(0);
            if (scope == ModuleTreeClipboard::Scope::Children)
            {
                return validChildren(model, firstColumn);
            }

            QList<TreeRow> rows;
            std::optional<ModuleItem::TreeItemType> kind = kindOfRow(firstColumn);
            if (firstColumn.isValid() && kind.has_value())
            {
                rows.append({firstColumn, kind.value()});
            }
            return rows;
        }

        /**
         * Replaces every control character by a space.
         *
         * @param text - The text as found in the netlist.
         * @returns the text without control characters.
         */
        QString withoutControlCharacters(const QString& text)
        {
            QString cleaned = text;
            for (QChar& character : cleaned)
            {
                if (character.unicode() < 0x20 || character.unicode() == 0x7F)
                {
                    character = QChar(' ');
                }
            }
            return cleaned;
        }

        /**
         * Builds the label of a row, e.g., `gate and_0 (id 5, type AND2)`. Control characters in name and type are
         * replaced by spaces so that the label stays on one line.
         *
         * @param row - The row.
         * @param escapeHtml - `true` to escape the characters in name and type that have a meaning in HTML.
         * @returns the label.
         */
        QString rowLabel(const TreeRow& row, bool escapeHtml)
        {
            QString name = withoutControlCharacters(row.index.data(Qt::DisplayRole).toString());
            QString id   = row.index.siblingAtColumn(1).data(Qt::DisplayRole).toString();
            QString type;
            if (row.kind != ModuleItem::TreeItemType::Net)
            {
                type = withoutControlCharacters(row.index.siblingAtColumn(2).data(Qt::DisplayRole).toString());
            }

            if (escapeHtml)
            {
                name = name.toHtmlEscaped();
                id   = id.toHtmlEscaped();
                type = type.toHtmlEscaped();
            }

            QString label = kindName(row.kind) + " " + name + " (id " + id;
            if (!type.isEmpty())
            {
                label += ", type " + type;
            }
            label += ")";
            return label;
        }

        /**
         * Builds the label of a grouping, e.g., `grouping inputs (id 1)`. Control characters in the name are replaced
         * by spaces so that the label stays on one line.
         *
         * @param grouping - The grouping.
         * @param escapeHtml - `true` to escape the characters in the name that have a meaning in HTML.
         * @returns the label.
         */
        QString groupingLabel(const ModuleTreeClipboard::GroupingTree& grouping, bool escapeHtml)
        {
            QString name = withoutControlCharacters(grouping.name);
            if (escapeHtml)
            {
                name = name.toHtmlEscaped();
            }
            return "grouping " + name + " (id " + QString::number(grouping.id) + ")";
        }

        /**
         * Appends the lines for all rows below a parent to a text.
         *
         * @param model - The model to read from.
         * @param parent - The parent of the rows.
         * @param prefix - The indentation of the rows, made up of the branch lines of their ancestors.
         * @param text - The text to append to.
         */
        void appendTextChildren(const QAbstractItemModel* model, const QModelIndex& parent, const QString& prefix, QString& text)
        {
            QList<TreeRow> children = validChildren(model, parent);
            for (int i = 0; i < children.size(); i++)
            {
                bool isLast = (i == children.size() - 1);
                text += prefix + (isLast ? "└── " : "├── ") + rowLabel(children.at(i), false) + "\n";
                appendTextChildren(model, children.at(i).index, prefix + (isLast ? "    " : "│   "), text);
            }
        }

        /**
         * Appends a list of rows, each with the lists of the rows below it nested into its item, to a HTML fragment.
         *
         * @param model - The model to read from.
         * @param rows - The rows of the list, must not be empty.
         * @param depth - The number of indentation steps of the list.
         * @param listTag - The opening tag of the list.
         * @param html - The fragment to append to.
         */
        void appendHtmlList(const QAbstractItemModel* model, const QList<TreeRow>& rows, int depth, const QString& listTag, QString& html)
        {
            QString listIndent = QString(2 * depth, ' ');
            QString itemIndent = QString(2 * (depth + 1), ' ');

            html += listIndent + listTag + "\n";
            for (const TreeRow& row : rows)
            {
                html += itemIndent + "<li class=\"" + kindName(row.kind) + "\">" + rowLabel(row, true);

                QList<TreeRow> children = validChildren(model, row.index);
                if (!children.isEmpty())
                {
                    html += "\n";
                    appendHtmlList(model, children, depth + 2, "<ul>", html);
                    html += itemIndent;
                }
                html += "</li>\n";
            }
            html += listIndent + "</ul>\n";
        }
    }    // namespace

    QString ModuleTreeClipboard::toText(const QAbstractItemModel* model, const QModelIndex& index, Scope scope)
    {
        QString text;
        for (const TreeRow& row : topLevelRows(model, index, scope))
        {
            text += rowLabel(row, false) + "\n";
            appendTextChildren(model, row.index, QString(), text);
        }
        return text;
    }

    QString ModuleTreeClipboard::toHtml(const QAbstractItemModel* model, const QModelIndex& index, Scope scope)
    {
        QString html;
        QList<TreeRow> rows = topLevelRows(model, index, scope);
        if (!rows.isEmpty())
        {
            appendHtmlList(model, rows, 0, "<ul class=\"hal-module-tree\">", html);
        }
        return html;
    }

    QString ModuleTreeClipboard::toString(const QAbstractItemModel* model, const QModelIndex& index, Scope scope, Format format)
    {
        if (format == Format::Html)
        {
            return toHtml(model, index, scope);
        }
        return toText(model, index, scope);
    }

    QString ModuleTreeClipboard::groupingsToText(const QList<GroupingTree>& groupings)
    {
        QString text;
        for (const GroupingTree& grouping : groupings)
        {
            text += groupingLabel(grouping, false) + "\n";
            if (grouping.content)
            {
                appendTextChildren(grouping.content, QModelIndex(), QString(), text);
            }
        }
        return text;
    }

    QString ModuleTreeClipboard::groupingsToHtml(const QList<GroupingTree>& groupings)
    {
        QString html;
        if (groupings.isEmpty())
        {
            return html;
        }

        // the groupings take the place of the top level rows, their content is nested like in toHtml()
        QString itemIndent = QString(2, ' ');
        html += "<ul class=\"hal-module-tree\">\n";
        for (const GroupingTree& grouping : groupings)
        {
            html += itemIndent + "<li class=\"grouping\">" + groupingLabel(grouping, true);

            QList<TreeRow> children;
            if (grouping.content)
            {
                children = validChildren(grouping.content, QModelIndex());
            }
            if (!children.isEmpty())
            {
                html += "\n";
                appendHtmlList(grouping.content, children, 2, "<ul>", html);
                html += itemIndent;
            }
            html += "</li>\n";
        }
        html += "</ul>\n";
        return html;
    }

    QString ModuleTreeClipboard::groupingsToString(const QList<GroupingTree>& groupings, Format format)
    {
        if (format == Format::Html)
        {
            return groupingsToHtml(groupings);
        }
        return groupingsToText(groupings);
    }

    void ModuleTreeClipboard::copyToClipboard(const QString& content, Format format)
    {
        if (content.isEmpty())
        {
            return;
        }

        if (format == Format::Html)
        {
            // the plain text flavor holds the markup, so that it can be pasted into an editor as well
            QMimeData* mimeData = new QMimeData;
            mimeData->setHtml(content);
            mimeData->setText(content);
            QApplication::clipboard()->setMimeData(mimeData);    // the clipboard takes ownership
        }
        else
        {
            QApplication::clipboard()->setText(content);
        }
    }

    void ModuleTreeClipboard::copySubtree(const QPersistentModelIndex& index, Format format)
    {
        // a menu entry may be triggered after the row it was opened for is gone
        if (!index.isValid())
        {
            return;
        }
        QString content = toString(index.model(), index, Scope::Subtree, format);
        copyToClipboard(content, format);
    }

    void ModuleTreeClipboard::addFormatActions(QMenu* menu, const QString& subject, const std::function<void(Format)>& callback)
    {
        menu->addAction(subject + " as text", [callback]() { callback(Format::Text); });
        menu->addAction(subject + " as HTML", [callback]() { callback(Format::Html); });
    }
}    // namespace hal
