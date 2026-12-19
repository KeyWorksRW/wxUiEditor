/////////////////////////////////////////////////////////////////////////////
// Purpose:   Navigation Panel
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../LICENSE
/////////////////////////////////////////////////////////////////////////////

#pragma once

#include <map>
#include <memory>

#include <wx/event.h>     // Event classes
#include <wx/menu.h>      // wxMenu and wxMenuBar classes
#include <wx/panel.h>     // Base header for wxPanel
#include <wx/treectrl.h>  // wxTreeCtrl base header
#include <wx/window.h>    // wxWindowBase class - the interface of wxWindow

#include "gen_enums.h"                   // Enumerations for generators
#include "wxue_namespace/wxue_string.h"  // wxue::string

using namespace GenEnum;

enum class ExpansionFlag : unsigned int
{
    include_children = 1 << 0,
    expand = 1 << 1,
};

constexpr ExpansionFlag operator|(ExpansionFlag lhs, ExpansionFlag rhs)
{
    return static_cast<ExpansionFlag>(static_cast<unsigned int>(lhs) |
                                      static_cast<unsigned int>(rhs));
}

class CustomEvent;
class MainFrame;
class NavToolbar;
class Node;

class NavigationPanel : public wxPanel
{
public:
    NavigationPanel(wxWindow* parent);

    void SetMainFrame(MainFrame* frame);

    void ChangeExpansion(Node* node, ExpansionFlag flags = ExpansionFlag::include_children |
                                                           ExpansionFlag::expand);

    void EraseAllMaps(Node* node);
    void AddAllChildren(Node* node_parent);
    void ExpandAllNodes(Node* node);

    // Call this to refresh all the children of the specified parent, e.g. after all the
    // children have been sorted.
    void RefreshParent(Node* parent);

    // Sorts the children of a wxGridBagSizer by row/column (the order used when the project is
    // saved and reloaded) and rebuilds its navigation display, preserving the current selection.
    void RefreshGridBagDisplay(Node* gridbag);

    // This will expand the specified node and collapse all other siblings
    void ExpandCollapse(Node* node);

    void InsertNode(Node* node);
    void DeleteNode(Node* node);

    NavToolbar* GetToolbar() { return m_toolbar; }

protected:
    [[nodiscard]] Node* GetNode(wxTreeItemId item);

    int GetImageIndex(Node* node);
    wxue::string GetDisplayName(Node* node) const;
    void UpdateDisplayName(wxTreeItemId tree_item, Node* node);

    // Event handlers without parameters are called by lambda's, which means the function can also
    // be called directly without needing an event.

    void OnProjectUpdated();

    // Event handlers

    void OnBeginDrag(wxTreeEvent& event);
    void OnEndDrag(wxTreeEvent& event);
    void OnItemCollapsing(wxTreeEvent& event);
    void OnRightClick(wxTreeEvent& event);
    void OnSelChanged(wxTreeEvent& event);

    void OnUpdateEvent(wxUpdateUIEvent& event);

    void OnCollExpand(wxCommandEvent& event);
    void OnCollapse(wxCommandEvent& event);
    void OnExpand(wxCommandEvent& event);

    void OnNodeCreated(CustomEvent& event);
    void OnNodeSelected(CustomEvent& event);
    void OnNodePropChange(CustomEvent& event);
    void OnMultiPropChange(CustomEvent& event);
    void OnParentChange(CustomEvent& event);
    void OnPositionChange(CustomEvent& event);

private:
    using NodeTreeMap = std::map<Node*, wxTreeItemId>;
    using TreeNodeMap = std::map<wxTreeItemId, Node*>;
    using IconIndexMap = std::map<GenName, int>;

    MainFrame* m_pMainFrame { nullptr };

    // wxTreeItemId is a class, so you can't use it as a key in a std::unordered map because you
    // can't use the built-in hash algorithm. We don't need to sort the Node pointers using std::map
    // but it avoids the overhead of hashing the pointer, so a std::unordered_map isn't likely to be
    // significantly faster.

    NodeTreeMap m_node_tree_map;
    TreeNodeMap m_tree_node_map;

    // Preserves expansion state across a full tree rebuild (Undo/Redo). Keyed by Node* so
    // identity survives in-place mutations (the stale wxTreeItemId's are discarded).
    using ExpansionMap = std::map<Node*, bool>;
    ExpansionMap m_saved_expansion_state;
    Node* m_expansion_root { nullptr };  // :project root captured when state was saved

    // Weak reference to the project node currently displayed in the tree. Using weak_ptr avoids
    // keeping the previous project alive and reliably detects a replaced project by expiry.
    std::weak_ptr<Node> m_displayed_project;

    IconIndexMap m_icon_index;

    wxTreeCtrl* m_tree_ctrl { nullptr };

    wxTreeItemId m_drag_node {};
    NavToolbar* m_toolbar { nullptr };

    bool m_isSelChangeSuspended { false };

    void SaveExpansionState(Node* root);
    void RestoreExpansionState();
};
