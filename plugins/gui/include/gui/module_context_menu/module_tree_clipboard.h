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

#pragma once

#include "hal_core/defines.h"

#include <QList>
#include <QModelIndex>
#include <QPersistentModelIndex>
#include <QString>
#include <functional>

class QAbstractItemModel;
class QMenu;

namespace hal
{
    /**
     * Copies the tree of modules, gates and nets shown by an item view to the clipboard, as plain text or as HTML.
     *
     * The tree is read from the model the view shows, which is a proxy model in most cases, so that the copy has the
     * rows, the order and the nesting the user sees. A model has to provide the name, the ID and the type of an
     * element as Qt::DisplayRole of the columns 0, 1 and 2, and the kind of the element (see ModuleItem::TreeItemType)
     * as ModuleModel::sTreeItemTypeRole of column 0. A row without a valid kind is left out together with all rows
     * below it.
     */
    class ModuleTreeClipboard
    {
    public:
        /**
         * The formats a tree can be copied in.
         */
        enum class Format
        {
            Text,
            Html
        };

        /**
         * The part of the model that is copied relative to a given index.
         */
        enum class Scope
        {
            Subtree,    ///< the row of the index and everything below it
            Children    ///< everything below the index but not its own row, an invalid index stands for the entire model
        };

        /**
         * A grouping together with the tree of its content, as the 'Show content' dialog of the Groupings widget
         * displays it.
         */
        struct GroupingTree
        {
            u32 id;                               ///< the ID of the grouping
            QString name;                         ///< the name of the grouping
            const QAbstractItemModel* content;    ///< the model that holds the content of the grouping at its top level
        };

        /**
         * Formats a tree as plain text, one line per row, with the branches drawn like the `tree` command does. Every
         * line ends with a line break. Rows at the top level are not indented.
         *
         * @param model - The model to read the tree from.
         * @param index - The index the scope refers to.
         * @param scope - The part of the model to format.
         * @returns the formatted tree, an empty string if there is no row to format.
         */
        static QString toText(const QAbstractItemModel* model, const QModelIndex& index, Scope scope);

        /**
         * Formats a tree as HTML fragment of nested lists. The outermost list has the class `hal-module-tree`, every
         * list item has the kind of its element as class (`module`, `gate` or `net`). Names and types are escaped.
         *
         * @param model - The model to read the tree from.
         * @param index - The index the scope refers to.
         * @param scope - The part of the model to format.
         * @returns the formatted tree, an empty string if there is no row to format.
         */
        static QString toHtml(const QAbstractItemModel* model, const QModelIndex& index, Scope scope);

        /**
         * Formats a tree in the given format, see toText() and toHtml().
         *
         * @param model - The model to read the tree from.
         * @param index - The index the scope refers to.
         * @param scope - The part of the model to format.
         * @param format - The format of the result.
         * @returns the formatted tree, an empty string if there is no row to format.
         */
        static QString toString(const QAbstractItemModel* model, const QModelIndex& index, Scope scope, Format format);

        /**
         * Formats groupings as plain text. Every grouping is a row at the top level, e.g.,
         * `grouping inputs (id 1)`, with the tree of its content below it, see toText().
         *
         * @param groupings - The groupings in the order they are formatted.
         * @returns the formatted groupings, an empty string if the list is empty.
         */
        static QString groupingsToText(const QList<GroupingTree>& groupings);

        /**
         * Formats groupings as HTML fragment of nested lists. Every grouping is an item of the outermost list with
         * the class `grouping`, with the lists of its content nested into it, see toHtml().
         *
         * @param groupings - The groupings in the order they are formatted.
         * @returns the formatted groupings, an empty string if the list is empty.
         */
        static QString groupingsToHtml(const QList<GroupingTree>& groupings);

        /**
         * Formats groupings in the given format, see groupingsToText() and groupingsToHtml().
         *
         * @param groupings - The groupings in the order they are formatted.
         * @param format - The format of the result.
         * @returns the formatted groupings, an empty string if the list is empty.
         */
        static QString groupingsToString(const QList<GroupingTree>& groupings, Format format);

        /**
         * Puts a formatted tree on the clipboard. HTML is offered to other applications both as HTML and as plain
         * text that holds the markup. An empty tree leaves the clipboard as it is.
         *
         * @param content - The formatted tree as returned by toText() or toHtml().
         * @param format - The format of the content.
         */
        static void copyToClipboard(const QString& content, Format format);

        /**
         * Copies the row of an index and everything below it to the clipboard, as a right-click on a module does.
         * Nothing is copied if the index has become invalid in the meantime.
         *
         * @param index - The index of the row, in the model the view shows.
         * @param format - The format to copy the tree in.
         */
        static void copySubtree(const QPersistentModelIndex& index, Format format);

        /**
         * Adds one entry per format to a menu, labeled with what is copied and the format, e.g., `Module tree as text`.
         *
         * @param menu - The menu to add the entries to.
         * @param subject - What is copied, put in front of the format in the label.
         * @param callback - Called with the format of the entry the user has chosen.
         */
        static void addFormatActions(QMenu* menu, const QString& subject, const std::function<void(Format)>& callback);

    private:
        /**
         * Reads the kind of the element in a row.
         *
         * @param index - The index of the row in column 0.
         * @param kind - Set to the word for the kind of the element, also used as class of the HTML list item.
         * @returns `true` if the row has a valid kind, `false` otherwise.
         */
        static bool kindOfRow(const QModelIndex& index, QString& kind);

        /**
         * Collects the rows below a parent that have a valid kind, in the order of the model.
         *
         * @param model - The model to read from.
         * @param parent - The parent of the rows, an invalid index for the top level of the model.
         * @returns the indexes of the rows in column 0.
         */
        static QList<QModelIndex> validChildren(const QAbstractItemModel* model, const QModelIndex& parent);

        /**
         * Determines the rows that are at the top level of the formatted tree.
         *
         * @param model - The model to read from.
         * @param index - The index the scope refers to.
         * @param scope - The part of the model to format.
         * @returns the indexes of the rows in column 0.
         */
        static QList<QModelIndex> topLevelRows(const QAbstractItemModel* model, const QModelIndex& index, Scope scope);

        /**
         * Builds the label of a row, e.g., `gate and_0 (id 5, type AND2)`. Control characters in name and type are
         * replaced by spaces so that the label stays on one line.
         *
         * @param index - The index of the row in column 0, it must have a valid kind.
         * @param escapeHtml - `true` to escape the characters in name and type that have a meaning in HTML.
         * @returns the label.
         */
        static QString rowLabel(const QModelIndex& index, bool escapeHtml);

        /**
         * Builds the label of a grouping, e.g., `grouping inputs (id 1)`. Control characters in the name are replaced
         * by spaces so that the label stays on one line.
         *
         * @param grouping - The grouping.
         * @param escapeHtml - `true` to escape the characters in the name that have a meaning in HTML.
         * @returns the label.
         */
        static QString groupingLabel(const GroupingTree& grouping, bool escapeHtml);

        /**
         * Replaces every control character by a space.
         *
         * @param text - The text as found in the netlist.
         * @returns the text without control characters.
         */
        static QString withoutControlCharacters(const QString& text);

        /**
         * Appends the lines for all rows below a parent to a text.
         *
         * @param model - The model to read from.
         * @param parent - The parent of the rows.
         * @param prefix - The indentation of the rows, made up of the branch lines of their ancestors.
         * @param text - The text to append to.
         */
        static void appendTextChildren(const QAbstractItemModel* model, const QModelIndex& parent, const QString& prefix, QString& text);

        /**
         * Appends a list of rows, each with the lists of the rows below it nested into its item, to a HTML fragment.
         *
         * @param model - The model to read from.
         * @param rows - The rows of the list, must not be empty.
         * @param depth - The number of indentation steps of the list.
         * @param listTag - The opening tag of the list.
         * @param html - The fragment to append to.
         */
        static void appendHtmlList(const QAbstractItemModel* model, const QList<QModelIndex>& rows, int depth, const QString& listTag, QString& html);
    };
}    // namespace hal
