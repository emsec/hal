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

namespace hal
{
    QString ModuleTreeClipboard::toText(const QAbstractItemModel* model, const QModelIndex& index, Scope scope)
    {
        QString text;
        for (const QModelIndex& row : topLevelRows(model, index, scope))
        {
            text += rowLabel(row, false) + "\n";
            appendTextChildren(model, row, QString(), text);
        }
        return text;
    }

    QString ModuleTreeClipboard::toHtml(const QAbstractItemModel* model, const QModelIndex& index, Scope scope)
    {
        QString html;
        QList<QModelIndex> rows = topLevelRows(model, index, scope);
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

            QList<QModelIndex> children;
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

    bool ModuleTreeClipboard::kindOfRow(const QModelIndex& index, QString& kind)
    {
        QVariant itemType = index.data(ModuleModel::sTreeItemTypeRole);
        bool isNumber     = false;
        int typeValue     = itemType.toInt(&isNumber);
        if (!itemType.isValid() || !isNumber)
        {
            return false;
        }

        switch (typeValue)
        {
            case static_cast<int>(ModuleItem::TreeItemType::Module):
                kind = "module";
                return true;
            case static_cast<int>(ModuleItem::TreeItemType::Gate):
                kind = "gate";
                return true;
            case static_cast<int>(ModuleItem::TreeItemType::Net):
                kind = "net";
                return true;
            default:
                return false;
        }
    }

    QList<QModelIndex> ModuleTreeClipboard::validChildren(const QAbstractItemModel* model, const QModelIndex& parent)
    {
        QList<QModelIndex> children;
        QString kind;
        int rows = model->rowCount(parent);
        for (int row = 0; row < rows; row++)
        {
            QModelIndex child = model->index(row, 0, parent);
            if (child.isValid() && kindOfRow(child, kind))
            {
                children.append(child);
            }
        }
        return children;
    }

    QList<QModelIndex> ModuleTreeClipboard::topLevelRows(const QAbstractItemModel* model, const QModelIndex& index, Scope scope)
    {
        if (!model || (index.isValid() && index.model() != model))
        {
            return QList<QModelIndex>();
        }

        // rows hang below the index of their parent in column 0
        QModelIndex firstColumn = index.siblingAtColumn(0);
        if (scope == Scope::Children)
        {
            return validChildren(model, firstColumn);
        }

        QList<QModelIndex> rows;
        QString kind;
        if (firstColumn.isValid() && kindOfRow(firstColumn, kind))
        {
            rows.append(firstColumn);
        }
        return rows;
    }

    QString ModuleTreeClipboard::rowLabel(const QModelIndex& index, bool escapeHtml)
    {
        QString kind;
        kindOfRow(index, kind);

        QString name = withoutControlCharacters(index.data(Qt::DisplayRole).toString());
        QString id   = index.siblingAtColumn(1).data(Qt::DisplayRole).toString();
        QString type;
        if (kind != "net")
        {
            type = withoutControlCharacters(index.siblingAtColumn(2).data(Qt::DisplayRole).toString());
        }

        if (escapeHtml)
        {
            name = name.toHtmlEscaped();
            id   = id.toHtmlEscaped();
            type = type.toHtmlEscaped();
        }

        QString label = kind + " " + name + " (id " + id;
        if (!type.isEmpty())
        {
            label += ", type " + type;
        }
        label += ")";
        return label;
    }

    QString ModuleTreeClipboard::groupingLabel(const GroupingTree& grouping, bool escapeHtml)
    {
        QString name = withoutControlCharacters(grouping.name);
        if (escapeHtml)
        {
            name = name.toHtmlEscaped();
        }
        return "grouping " + name + " (id " + QString::number(grouping.id) + ")";
    }

    QString ModuleTreeClipboard::withoutControlCharacters(const QString& text)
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

    void ModuleTreeClipboard::appendTextChildren(const QAbstractItemModel* model, const QModelIndex& parent, const QString& prefix, QString& text)
    {
        QList<QModelIndex> children = validChildren(model, parent);
        for (int i = 0; i < children.size(); i++)
        {
            bool isLast = (i == children.size() - 1);
            text += prefix + (isLast ? "└── " : "├── ") + rowLabel(children.at(i), false) + "\n";
            appendTextChildren(model, children.at(i), prefix + (isLast ? "    " : "│   "), text);
        }
    }

    void ModuleTreeClipboard::appendHtmlList(const QAbstractItemModel* model, const QList<QModelIndex>& rows, int depth, const QString& listTag, QString& html)
    {
        QString listIndent = QString(2 * depth, ' ');
        QString itemIndent = QString(2 * (depth + 1), ' ');
        QString kind;

        html += listIndent + listTag + "\n";
        for (const QModelIndex& row : rows)
        {
            kindOfRow(row, kind);
            html += itemIndent + "<li class=\"" + kind + "\">" + rowLabel(row, true);

            QList<QModelIndex> children = validChildren(model, row);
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
}    // namespace hal
