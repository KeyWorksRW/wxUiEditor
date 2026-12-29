/////////////////////////////////////////////////////////////////////////////
// Purpose:   SubMenu Generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [10-03-2026]

#include <wx/menu.h>  // wxMenu and wxMenuBar classes

#include "gen_common.h"                  // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"               // Common XRC generating functions
#include "image_gen.h"                   // CommonArtHeaderBundleName()
#include "image_handler.h"               // ImageHandler class
#include "node.h"                        // Node class
#include "wxue_namespace/wxue_string.h"  // wxue::string

#include "gen_submenu.h"

bool SubMenuGenerator::ConstructionCode(Code& code)
{
    if (code.is_typescript())
    {
        // const submenu = createWxMenuNew(createWxString("").ptr, 0)!
        // (wxMenu_gen.ts:465) -- the same factory the wxMenu generator uses. The constructor
        // title must stay empty: the label is passed to AppendSubMenu()/AppendSub() in
        // AfterChildrenCode(). On MSW, wxMenu::Init()/SetTitle() inserts a bold wxID_NONE popup
        // item plus separator for a non-empty title (wxWidgets src/msw/menu.cpp:127-145,
        // 751-798), so a non-empty title would duplicate the submenu label inside its popup.
        code.Str("const ")
            .NodeName()
            .Str(" = createWxMenuNew(createWxString(\"\").ptr, 0)!")
            .Str(code.get_traits().stmt_end);
        return true;
    }

    if (code.is_fortran())
    {
        // submenu = wx_menu_create("", 0) (wx_menu.f90:292). The constructor title stays empty:
        // the label is passed to wx_menu_append_sub() below. A non-empty title would insert a
        // duplicate wxID_NONE popup item on MSW.
        code.NodeName().Str(" = wx_menu_create(\"\", 0)");
        return true;
    }

    if (code.is_go())
    {
        // submenu := wx.NewMenu("", 0) -- the constructor title stays empty: the label is passed
        // to AppendSubMenu()/AppendSub() in AfterChildrenCode(). A non-empty title would insert a
        // duplicate wxID_NONE popup item on MSW (wxMenu::Init()/SetTitle()).
        code.NodeName().Str(" := wx.NewMenu(\"\", 0)");
        return true;
    }

    if (code.is_julia())
    {
        // submenu = wxMenu() -- the zero-argument constructor (wxmenu_gen.jl:27). The constructor
        // title stays empty: the label is passed to append_sub!/append_sub_menu below. A non-empty
        // title would insert a duplicate wxID_NONE popup item on MSW.
        code.AddAuto().NodeName().Str(" = wxMenu()");
        return true;
    }

    if (code.is_luajit())
    {
        // local submenu = wx_classes.wxMenu.Create("", 0) -- the kwxLuaJIT factory takes the title
        // and the style (wxmenu_gen.lua:31). The constructor title stays empty: the label is
        // passed to AppendSubMenu()/AppendSub() in AfterChildrenCode(). On MSW a non-empty title
        // would insert a duplicate wxID_NONE popup item inside the submenu.
        code.Str("local ").NodeName().Str(" = wx_classes.wxMenu.Create(\"\", 0)");
        return true;
    }

    if (code.is_rust())
    {
        // let submenu = Menu::new(""); -- Menu::new(title) (src/menu.rs:190). The constructor title
        // must stay empty: the label is passed to append_sub()/append_sub_menu() in
        // AfterChildrenCode(). On MSW a non-empty wxMenu title inserts a bold wxID_NONE popup item
        // plus separator, so it would duplicate the submenu label inside its popup.
        code.Str("let ")
            .NodeName()
            .Str(" = ")
            .Str(GetRustFactoryName("wxMenu"))
            .Str("::new(\"\")")
            .Str(code.get_traits().stmt_end);
        return true;
    }

    code.AddAuto().NodeName().CreateClass(false, "wxMenu").EndFunction();

    return true;
}

bool SubMenuGenerator::AfterChildrenCode(Code& code)
{
    const Node* node =
        code.node();  // This is just for code readability -- could just use code.node() everywhere
    wxue::string submenu_item_name;

    if (node->HasValue(prop_bitmap))
    {
        if (code.is_cpp())
        {
            code += "auto* ";
        }
        const size_t name_offset = code.size();
        code.NodeName();
        submenu_item_name.assign(code.data() + name_offset, code.size() - name_offset);
        code.Str("_item = ");
        submenu_item_name << "_item";
    }

    // When an id is set, use the id-taking wxMenu::Append() overload so the submenu item can be
    // enabled, disabled, or updated by id. Leaving it at the wxID_ANY default keeps
    // AppendSubMenu(), whose item is created with wxID_ANY -- the same output as before this
    // property existed. HasValue() is not usable here: it only reports whether the value is
    // non-empty, and the property's default is the non-empty string "wxID_ANY".
    const wxue::string id_value = node->as_string(prop_id);
    const bool has_id = !id_value.empty() && !id_value.is_sameas("wxID_ANY", wxue::CASE::either);

    if (code.is_typescript())
    {
        // menu.AppendSubMenu(submenu.ptr, createWxString("&Sub").ptr, createWxString("").ptr)
        // (wxMenu_gen.ts:26) or, when an id is set, the id-taking
        // menu.AppendSub(id, createWxString("&Sub").ptr, submenu.ptr, createWxString("").ptr)
        // (wxMenu_gen.ts:130). wxMenu declares no Append(id, label, submenu) overload.
        if (node->get_Parent() != nullptr && node->get_Parent()->is_Gen(gen_PopupMenu))
        {
            code.FormFunction(has_id ? "AppendSub(" : "AppendSubMenu(");
        }
        else
        {
            code.ParentName().Function(has_id ? "AppendSub(" : "AppendSubMenu(");
        }
        if (has_id)
        {
            // kwxTypeScript exports the bare constant name (ID_EXIT, ID_ANY) -- there is no
            // wxID_* symbol (kwx_constants_gen.ts:1654) -- so the id must go through the
            // language constant mapping, not the raw property text. Add(prop_id) also resolves a
            // numeric assignment (id="NAME=number") and lets gen_typescript.cpp import the name.
            code.Add(prop_id).Str(", createWxString(");
            code.QuotedString(prop_label);
            code.Str(").ptr, ").NodeName().Str(".ptr, createWxString(\"\").ptr");
        }
        else
        {
            code.NodeName().Str(".ptr, createWxString(");
            code.QuotedString(prop_label);
            code.Str(").ptr, createWxString(\"\").ptr");
        }
        code.EndFunction();
        return true;
    }

    if (code.is_fortran())
    {
        // call wx_menu_append_sub(menu, id, "label", submenu, "") -- a subroutine
        // (wx_menu.f90:265); wx_menu_append_sub_menu returns a wxmenuitem_t that cannot be
        // discarded. The id is wxID_ANY() when the submenu sets none.
        code.Str("call wx_menu_append_sub(")
            .ParentName()
            .Comma()
            .Str(has_id ? GetFortranIdExpression(code.node()) : code.FfiConstant("ID_ANY"))
            .Comma()
            .QuotedString(prop_label)
            .Comma()
            .NodeName()
            .Comma();
        if (node->HasValue(prop_help))
        {
            code.QuotedString(prop_help);
        }
        else
        {
            code.Str("\"\"");
        }
        code.EndFunction();
        return true;
    }

    if (code.is_go())
    {
        // menu.AppendSubMenu(submenu.Ptr(), "&Sub", "") (menu_gen.go:25) or, when an id is set,
        // menu.AppendSub(id, "&Sub", submenu.Ptr(), "") (menu_gen.go:126). The id is the literal
        // number for an explicit numeric assignment (id="NAME=number").
        if (node->get_Parent() != nullptr && node->get_Parent()->is_Gen(gen_PopupMenu))
        {
            code.FormFunction(has_id ? "AppendSub(" : "AppendSubMenu(");
        }
        else
        {
            code.ParentName().Function(has_id ? "AppendSub(" : "AppendSubMenu(");
        }
        if (has_id)
        {
            code.Add(prop_id).Comma();
            code.QuotedString(prop_label);
            code.Comma().NodeName().Str(".Ptr()");
            code.Comma();
        }
        else
        {
            code.NodeName().Str(".Ptr()");
            code.Comma();
            code.QuotedString(prop_label);
            code.Comma();
        }
        if (node->HasValue(prop_help))
        {
            code.QuotedString(prop_help);
        }
        else
        {
            code.Str("\"\"");
        }
        code.EndFunction();
        return true;
    }

    if (code.is_luajit())
    {
        // menu:AppendSubMenu(submenu, "label", "") (wxmenu_gen.lua:50) or, when an id is set,
        // menu:AppendSub(id, "label", submenu, "") (wxmenu_gen.lua:139).
        if (node->get_Parent() != nullptr && node->get_Parent()->is_Gen(gen_PopupMenu))
        {
            code.FormFunction(has_id ? "AppendSub(" : "AppendSubMenu(");
        }
        else
        {
            code.ParentName().Function(has_id ? "AppendSub(" : "AppendSubMenu(");
        }
        if (has_id)
        {
            code.Str(GetLuaJITIdExpression(code.node())).Comma();
            code.QuotedString(prop_label).Comma().NodeName().Comma();
        }
        else
        {
            code.NodeName().Comma().QuotedString(prop_label).Comma();
        }
        if (node->HasValue(prop_help))
        {
            code.QuotedString(prop_help);
        }
        else
        {
            code.Str("\"\"");
        }
        code.EndFunction();
        return true;
    }

    if (code.is_julia())
    {
        // append_sub!(menu, id, "label", submenu, "") when an id is set (wxmenu_gen.jl:165) or
        // append_sub_menu(menu, submenu, "label", "") otherwise (wxmenu_gen.jl:39). The kwxJulia
        // spelling is free-function style with the receiver first; the id is the literal number
        // for an explicit numeric assignment (id="NAME=number").
        code.Str(has_id ? "append_sub!(" : "append_sub_menu(").ParentName();
        if (has_id)
        {
            code.Comma()
                .Str(GetJuliaIdExpression(code.node()))
                .Comma()
                .QuotedString(prop_label)
                .Comma()
                .NodeName()
                .Comma();
            if (node->HasValue(prop_help))
            {
                code.QuotedString(prop_help);
            }
            else
            {
                code.Str("\"\"");
            }
        }
        else
        {
            code.Comma().NodeName().Comma().QuotedString(prop_label).Comma();
            if (node->HasValue(prop_help))
            {
                code.QuotedString(prop_help);
            }
            else
            {
                code.Str("\"\"");
            }
        }
        code.EndFunction();
        return true;
    }

    if (code.is_rust())
    {
        // menu.append_sub(id, text, &submenu, help) (src/menu.rs:176) or
        // let _ = menu.append_sub_menu(&submenu, text, help) (src/menu.rs:65). The latter returns
        // Option<MenuItem>, which is `must_use`, so `let _ =` precedes the receiver.
        if (!has_id)
        {
            code.Str("let _ = ");
        }
        code.ParentName();
        if (has_id)
        {
            code.Function("AppendSub(").Str(GetRustIdExpression(code.node())).Comma();
            code.QuotedString(prop_label);
            code.Str(", &");
            code.NodeName();
            code.Comma();
            if (node->HasValue(prop_help))
            {
                code.QuotedString(prop_help);
            }
            else
            {
                code.Str("\"\"");
            }
            code.Str(")").Str(code.get_traits().stmt_end);
        }
        else
        {
            code.Function("AppendSubMenu(").Str("&").NodeName().Comma();
            code.QuotedString(prop_label);
            code.Comma();
            if (node->HasValue(prop_help))
            {
                code.QuotedString(prop_help);
            }
            else
            {
                code.Str("\"\"");
            }
            code.Str(")").Str(code.get_traits().stmt_end);
        }
        return true;
    }

    if (node->get_Parent() != nullptr && node->get_Parent()->is_Gen(gen_PopupMenu))
    {
        code.FormFunction(has_id ? "Append(" : "AppendSubMenu(");
    }
    else
    {
        code.ParentName().Function(has_id ? "Append(" : "AppendSubMenu(");
    }

    // Every supported target exposes the id-taking submenu overload in the same
    // (id, label, submenu) argument order as wxMenu::Append(int, const wxString&, wxMenu*),
    // so a single argument sequence is emitted for all languages.
    if (has_id)
    {
        code.as_string(prop_id).Comma().QuotedString(prop_label).Comma().NodeName();
    }
    else
    {
        code.NodeName().Comma().QuotedString(prop_label);
    }
    code.EndFunction();

    if (node->HasValue(prop_bitmap))
    {
        code.Eol(eol_if_empty);
        if (code.is_cpp())
        {
            const wxue::string& description = node->as_string(prop_bitmap);
            const wxue::StringVector description_parts(description, BMP_PROP_SEPARATOR,
                                                       wxue::TRIM::both);
            wxue::string function_name = ProjectImages.GetBundleFuncName(description);
            if (function_name.empty())
            {
                function_name = CommonArtHeaderBundleName(&description_parts);
            }
            if (!function_name.empty())
            {
                // We get here if there is an Image List that contains the function to retrieve this
                // bundle.
                code.Str(submenu_item_name).Function("SetBitmap(");
                code << function_name;
                code.EndFunction();
            }

            else
            {
                wxue::string bundle_code;
                const bool is_vector_code = GenerateBundleCode(description, bundle_code);
                code.UpdateBreakAt();

                if (!is_vector_code)
                {
                    code.Str(submenu_item_name).Function("SetBitmap(");
                    code += bundle_code;
                    code.EndFunction();
                    // No Eol() here: EndFunction() plus the code writer handle statement
                    // termination, matching the function_name/vector/Python/Ruby branches below.
                }
                else  // bundle_code contains a vector
                {
                    // GenerateBundleCode() opens the block with '{' but never closes it, so
                    // CloseBrace() is required or the generated function is unbalanced.
                    code += bundle_code;
                    code.Tab().Str(submenu_item_name).Function("SetBitmap(");
                    code += "wxBitmapBundle::FromBitmaps(bitmaps)";
                    code.EndFunction().CloseBrace();
                }
            }
        }

        else if (code.is_python())
        {
            const bool is_list_created = PythonBitmapList(code, prop_bitmap);
            code.Str(submenu_item_name).Function("SetBitmap(");
            if (is_list_created)
            {
                code += "wx.BitmapBundle.FromBitmaps(bitmaps)";
            }
            else
            {
                code.Bundle(prop_bitmap);
            }
            code.EndFunction();
        }
        else if (code.is_ruby())
        {
            code.Str(submenu_item_name).Function("SetBitmap(").Bundle(prop_bitmap).EndFunction();
        }
    }

    return true;
}

bool SubMenuGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                   std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/menu.h>", set_src, set_hdr);

    return true;
}

int SubMenuGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    pugi::xml_node item = InitializeXrcObject(node, object);

    GenXrcObjectAttributes(node, item, "wxMenu");

    // A non-default prop_id is emitted as this object's name attribute by
    // GenXrcObjectAttributes(), so the XRC preview keeps the same id as the generated
    // Append(id, label, submenu) call; no separate id handling is needed here.
    ADD_ITEM_PROP(prop_label, "label")
    GenXrcBitmap(node, item, xrc_flags);

    return BaseGenerator::xrc_updated;
}
