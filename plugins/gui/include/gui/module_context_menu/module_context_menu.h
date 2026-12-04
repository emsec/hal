#pragma once

#include "hal_core/defines.h"
#include "gui/module_context_menu/module_tree_clipboard.h"

#include <QMenu>
#include <QSet>
#include <functional>

namespace hal {
    /**
     * Assembles the context menu entries that are shared by all widgets showing modules, gates, and nets.
     */
    class ModuleContextMenu
    {
        public:
            /**
             * Adds general context menu actions for a specified module.
             * 
             * @param contextMenu - The QMenu to which the actions are added to.
             * @param id - The id of the module on which the actions will operate.
             * @param treeToClipboard - If set, the "To clipboard" submenu gets one entry per format to copy the tree below
             *                          the module. It is called with the format the user has chosen. Widgets that show no
             *                          module tree leave it empty.
             */
            static void addModuleSubmenu(QMenu* contextMenu, u32 id, const std::function<void(ModuleTreeClipboard::Format)>& treeToClipboard = nullptr);
            /**
             * Adds general context menu actions for a specified gate.
             * 
             * @param contextMenu - The QMenu to which the actions are added to.
             * @param id - The id of the gate on which the actions will operate.
             */
            static void addGateSubmenu(QMenu* contextMenu, u32 id);
            /**
             * Adds general context menu actions for a specified net.
             * 
             * @param contextMenu - The QMenu to which the actions are added to.
             * @param id - The id of the net on which the actions will operate.
             */
            static void addNetSubmenu(QMenu* contextMenu, u32 id);
            /**
             * Adds general context menu actions for multiple specified netlist elements.
             * 
             * @param contextMenu - The QMenu to which the actions are added to.
             * @param modules - QSet with ids of modules on which the actions will operate.
             * @param gates - QSet with ids of gates on which the actions will operate.
             * @param nets - QSet with ids of nets on which the actions will operate.
             */
            static void addMultipleElementsSubmenu(QMenu* contextMenu, const QSet<u32>& modules = QSet<u32>(), const QSet<u32>& gates = QSet<u32>(), const QSet<u32>& nets = QSet<u32>());
    };
}
