/////////////////////////////////////////////////////////////////////////////
// Purpose:   wxCollapsiblePane generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2023 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

#include <wx/collpane.h>  // wxCollapsiblePane

#include "ffi_names.h"       // FfiLocalName -- the pane's local, shared by every kwx lane
#include "gen_common.h"      // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"   // Common XRC generating functions
#include "mainframe.h"       // MainFrame -- Main window frame
#include "mockup_content.h"  // MockupContent -- Mockup of a form's contents
#include "mockup_parent.h"   // MockupParent -- Top-level MockUp Parent window
#include "node.h"            // Node class
#include "pugixml.hpp"       // xml read/write/create/process
#include "utils.h"           // Utility functions that work with properties

#include "gen_collapsible.h"

wxObject* CollapsiblePaneGenerator::CreateMockup(Node* node, wxObject* parent)
{
    // ALWAYS add wxCP_NO_TLW_RESIZE to the Mockup version, otherwise the entire wxUiEditor main
    // window will be resized when the pane is collapsed or expanded.

    auto* widget = new wxCollapsiblePane(
        wxStaticCast(parent, wxWindow), wxID_ANY, node->as_wxString(prop_label),
        DlgPoint(node, prop_pos), DlgSize(node, prop_size), GetStyleInt(node) | wxCP_NO_TLW_RESIZE);

    if (getMockup()->IsShowingHidden())
    {
        widget->Collapse(false);
    }
    else
    {
        widget->Collapse(node->as_bool(prop_collapsed));
    }

    widget->Bind(wxEVT_COLLAPSIBLEPANE_CHANGED, &CollapsiblePaneGenerator::OnCollapse, this);

    return widget;
}

void CollapsiblePaneGenerator::OnCollapse(wxCollapsiblePaneEvent& event)
{
    if (auto* wxobject = event.GetEventObject(); wxobject)
    {
        auto* node = wxGetFrame().getMockup()->getNode(wxobject);

        if (wxGetFrame().getSelectedNode() != node)
        {
            wxGetFrame().getMockup()->SelectNode(wxobject);
        }
    }

    auto min_size = wxGetFrame().getMockup()->GetMockupContent()->GetSizer()->GetMinSize();
    wxGetFrame().getMockup()->GetMockupContent()->SetMinClientSize(min_size);
    wxGetFrame().getMockup()->Layout();
}

bool CollapsiblePaneGenerator::ConstructionCode(Code& code)
{
    // All six kwxFFI lanes construct through a factory whose shape is (parent, id, label, x, y,
    // width, height, style) -- the labelled_window kind GenFfiWindowCtor() already spells:
    // wx_collapsible_pane_create (wx_collapsible_pane.f90:25), wxCollapsiblePane
    // (wxcollapsiblepane_gen.jl:3), wx_classes.wxCollapsiblePane.Create
    // (wxcollapsiblepane_gen.lua:22), wx.NewCollapsiblePane (collapsiblepane_gen.go:21),
    // CollapsiblePane::new_full (src/collapsible_pane.rs:63), and createWxCollapsiblePane
    // (wxCollapsiblePane_gen.ts:57, which returns `wxCollapsiblePane | null` and is asserted).
    // Without this branch the lanes fell through to CreateClass(), which omits the geometry and
    // style, cannot spell the Fortran/Rust/TypeScript/LuaJIT factories, and leaves the local
    // undeclared in Rust and TypeScript.
    //
    // wxCP_DEFAULT_STYLE is this class's declared style default (src/xml/containers.xml:118-124)
    // and the node is initialized with it, so prop_style already carries the bit. The helper's own
    // default stays "0": GetFfiFactoryStyle() appends the default and then prop_style without
    // de-duping, so passing the constant there as well would emit the same bit twice.
    if (code.is_ffi())
    {
        GenFfiWindowCtor(code, "wxCollapsiblePane", FfiCtorKind::labelled_window, "0");
        return true;
    }

    code.AddAuto().NodeName().CreateClass();
    code.ValidParentName().Comma().as_string(prop_id).Comma().QuotedString(prop_label);
    code.PosSizeFlags(code::allow_scaling, true, "wxCP_DEFAULT_STYLE");

    return true;
}

bool CollapsiblePaneGenerator::SettingsCode(Code& code)
{
    if (!code.is_ffi())
    {
        if (code.IsTrue(prop_collapsed))
        {
            code.Eol(eol_if_empty).NodeName().Function("Collapse(").EndFunction();
        }
        else
        {
            code.Eol(eol_if_empty).NodeName().Function("Expand(").EndFunction();
        }
        return true;
    }

    // A wxCollapsiblePane is a container: its children and their sizer belong to the content
    // window wxCollapsiblePane::GetPane() returns, which is the indirection the C++ emitter spells
    // through ValidParentName() (code.cpp:1209). Fortran cannot hand a function result to the
    // polymorphic `class(wxwindow_t)` parent dummy, so the handle is materialized once, here --
    // right after the pane exists and before any child is constructed -- into the local
    // CollectFortranTree() declares, exactly as the compiled port does
    // (kwxFortran/samples/collpane/collpane.f90:335). GetFfiContentWindowRef() names the same
    // local, so the children and the sizer attach agree with this assignment.
    if (code.is_fortran() && code.node()->get_ChildCount() > 0)
    {
        code.Str(FfiLocalName(code.node(), GenLang::fortran))
            .Str("_content = wx_collapsible_pane_get_pane(")
            .NodeName()
            .Str(")");
    }

    // Fortran and Julia pass the receiver as an explicit first argument, so Code::Function()'s
    // operator form -- which concatenates onto the local (`collapsible_paneexpand(`) -- cannot be
    // used. The other four lanes are ordinary method calls. Declared signatures:
    // wx_collapsible_pane_collapse(self, collapse) / wx_collapsible_pane_expand(self)
    // (wx_collapsible_pane.f90:42/48), collapse!(obj, collapse) / expand!(obj)
    // (wxcollapsiblepane_gen.jl:17/23), :Collapse(collapse) / :Expand()
    // (wxcollapsiblepane_gen.lua:30/34), Collapse(collapse) / Expand()
    // (collapsiblepane_gen.go:33/37 and wxCollapsiblePane_gen.ts:17/21), collapse(collapse) /
    // expand() (src/collapsible_pane.rs:70/74). The C++/Python/Ruby path above is unchanged.
    //
    // A Fortran get_pane assignment precedes this statement, so the collapse/expand starts on a new
    // line; every other lane has an empty buffer and eol_if_needed writes nothing.
    code.Eol(eol_if_needed);
    const bool collapsed = code.IsTrue(prop_collapsed);
    if (code.is_fortran())
    {
        code.Str(collapsed ? "call wx_collapsible_pane_collapse(" :
                             "call wx_collapsible_pane_expand(")
            .NodeName();
        if (collapsed)
        {
            code.Str(", .true.");
        }
        code.Str(")");
    }
    else if (code.is_julia())
    {
        code.Str(collapsed ? "collapse!(" : "expand!(").NodeName();
        if (collapsed)
        {
            code.Str(", true");
        }
        code.Str(")");
    }
    else if (code.is_rust())
    {
        code.NodeName()
            .Str(collapsed ? ".collapse(true)" : ".expand()")
            .Str(code.get_traits().stmt_end);
    }
    else
    {
        code.NodeName().Function(collapsed ? "Collapse(" : "Expand(");
        if (collapsed)
        {
            code.True();
        }
        code.EndFunction();
    }

    return true;
}

bool CollapsiblePaneGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                           std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/collpane.h>", set_src, set_hdr);
    return true;
}

// ../../wxSnapShot/src/xrc/xh_collpane.cpp
// ../../../wxWidgets/src/xrc/xh_collpane.cpp

int CollapsiblePaneGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxCollapsiblePane");

    ADD_ITEM_PROP(prop_label, "label")
    ADD_ITEM_BOOL(prop_collapsed, "collapsed")

    GenXrcStylePosSize(node, item);
    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void CollapsiblePaneGenerator::RequiredHandlers(Node* /* node */, std::set<std::string>& handlers)
{
    handlers.emplace("wxCollapsiblePaneXmlHandler");
}
