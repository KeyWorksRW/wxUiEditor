//////////////////////////////////////////////////////////////////////////
// Purpose:   wxAnimationCtrl generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [12-11-2026]

#include <wx/animate.h>          // wxAnimation and wxAnimationCtrl
#include <wx/generic/animate.h>  // wxGenericAnimationCtrl
#include <wx/scopedptr.h>        // wxScopedPtr: scoped smart pointer class

#include "code.h"                               // Code -- Helper class for generating code
#include "ffi_names.h"                          // GetFortranParentRef / GetTypeScriptParentRef
#include "gen_common.h"                         // GeneratorLibrary -- Generator classes
#include "gen_xrc_utils.h"                      // Common XRC generating functions
#include "image_gen.h"                          // Functions for generating embedded images
#include "image_handler.h"                      // ImageHandler class
#include "node.h"                               // Node class
#include "project_handler.h"                    // ProjectHandler class
#include "pugixml.hpp"                          // xml read/write/create/process
#include "utils.h"                              // Utility functions that work with properties
#include "version.h"                            // Version numbers and other constants
#include "wxue_namespace/wxue_string.h"         // wxue::string, wxue::string_view
#include "wxue_namespace/wxue_string_vector.h"  // wxue::StringVector
#include "wxue_namespace/wxue_view_vector.h"    // wxue::ViewVector

#include "gen_animation.h"

wxObject* AnimationGenerator::CreateMockup(Node* node, wxObject* parent)
{
    if (node->as_string(prop_animation).contains(".ani", wxue::CASE::either))
    {
        auto* widget = new wxGenericAnimationCtrl(wxStaticCast(parent, wxWindow), wxID_ANY,
                                                  wxNullAnimation, DlgPoint(node, prop_pos),
                                                  DlgSize(node, prop_size), GetStyleInt(node));
        auto animation = widget->CreateAnimation();
        if (auto* prop = node->get_PropPtr(prop_animation); prop)
        {
            prop->as_animation(&animation);
        }

        widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);
        if (animation.IsOk())
        {
            widget->SetAnimation(animation);
            widget->Play();
        }
        return widget;
    }

    auto* widget =
        new wxAnimationCtrl(wxStaticCast(parent, wxWindow), wxID_ANY, wxNullAnimation,
                            DlgPoint(node, prop_pos), DlgSize(node, prop_size), GetStyleInt(node));
    auto animation = widget->CreateAnimation();
    if (auto* prop = node->get_PropPtr(prop_animation); prop)
    {
        prop->as_animation(&animation);
    }

    widget->Bind(wxEVT_LEFT_DOWN, &BaseGenerator::OnLeftClick, this);
    if (animation.IsOk())
    {
        widget->SetAnimation(animation);
        widget->Play();
    }
    return widget;
}

bool AnimationGenerator::ConstructionCode(Code& code)
{
    // The six kwxFFI lanes construct through their own factory. Every lane declares a
    // no-animation constructor and a separate `...WithAnimation` one, and `wxNullAnimation` is
    // unbound in Rust and TypeScript, so the no-animation factory is what the C++ emitter's
    // `wxNullAnimation` form corresponds to:
    //   - Fortran: wx_animation_ctrl_create(parent, id, x, y, w, h, style)
    //     (wx_animation_ctrl.f90:68)
    //   - Julia: wxAnimationCtrl(parent, id, x, y, w, h, style) (wxanimationctrl_gen.jl:3)
    //   - LuaJIT: wx_classes.wxAnimationCtrl.Create(...) (wxanimationctrl_gen.lua:22)
    //   - Go: wx.NewAnimationCtrl(...) (animationctrl_gen.go:43)
    //   - Rust: AnimationCtrl::new_full(&parent, id, x, y, w, h, style) (animation_ctrl.rs:81)
    //   - TypeScript: createWxAnimationCtrl(...) (wxAnimationCtrl_gen.ts:86)
    //
    // The generic variant (`use_generic`) is deliberately not honored: its wrapper shapes diverge
    // per lane (Rust takes Point/Size plus a name, Fortran a c_long style plus a name, TypeScript a
    // bigint style plus a name) and the property is a hidden compatibility flag that only
    // LoadProject can set -- see src/xml/widgets.xml:36.
    if (code.is_ffi())
    {
        if (code.is_fortran())
        {
            code.NodeName()
                .Str(" = wx_animation_ctrl_create(")
                .Str(GetFortranParentRef(code.node()));
            code.Comma().Str(GetFortranIdExpression(code.node()));
            GenFortranWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            return true;
        }

        if (code.is_julia())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wxAnimationCtrl(")
                .Str(GetJuliaParentRef(code.node()))
                .Comma();
            code.Str(GetJuliaIdExpression(code.node()));
            GenJuliaWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            return true;
        }

        if (code.is_luajit())
        {
            code.AddAuto()
                .NodeName()
                .Str(" = wx_classes.wxAnimationCtrl.Create(")
                .Str(GetLuaJITParentRef(code.node()))
                .Comma();
            code.Str(GetLuaJITIdExpression(code.node()));
            GenLuaJITWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            return true;
        }

        if (code.is_go())
        {
            code.NodeName()
                .Str(" := ")
                .Str(GetGoFactoryName("wxAnimationCtrl"))
                .Str("(")
                .Str(GetGoParentRef(code.node()));
            GenGoWindowIdArg(code);
            GenGoWindowPosSizeStyleArgs(code, "0");
            code.EndFunction();
            return true;
        }

        if (code.is_rust())
        {
            code.Str("let ").NodeName().Str(" = AnimationCtrl::new_full(");
            code.Str(GetRustParentRef(code.node())).Comma().Str(GetRustIdExpression(code.node()));
            GenRustWindowXywh(code);
            code.Comma()
                .Str(GetFfiFactoryStyle(code, "0"))
                .Str(")")
                .Str(code.get_traits().stmt_end);
            return true;
        }

        code.Str("const ")
            .NodeName()
            .Str(" = ")
            .Str(GetTypeScriptFactoryName("wxAnimationCtrl"))
            .Str("(")
            .Str(GetTypeScriptParentRef(code.node()))
            .Str(", ");
        if (code.HasValue(prop_id))
        {
            code.Add(prop_id);
        }
        else
        {
            code.Add("wxID_ANY");
        }
        GenTypeScriptWindowPosSizeStyleArgs(code, "0", false);
        code.Str(")!").Str(code.get_traits().stmt_end);
        return true;
    }

    if (code.get_language() == GenLang::ruby)
    {
        // wxRuby3 1.0.0 doesn't support the generic version of wxAnimationCtrl
        code.AddAuto().NodeName().CreateClass();
        code.ValidParentName().Comma().as_string(prop_id).Comma().CheckLineLength();

        // The animation argument is mandatory here: the comma above is emitted unconditionally, so
        // skipping the argument when prop_animation is unset truncates the call at the comma and
        // ruby rejects the file at parse time. The no-animation form pairs with the C++
        // wxNullAnimation argument.
        if (code.HasValue(prop_animation))
        {
            bool found_embedded = false;
            wxue::ViewVector parts(code.node()->as_string(prop_animation), ';');
            if (parts.size() > IndexImage)
            {
                if (const EmbeddedImage* embed = ProjectImages.GetEmbeddedImage(parts[IndexImage]);
                    embed)
                {
                    code.Str("get_animation(").Str("$").Str(embed->base_image().array_name) += ")";
                    found_embedded = true;
                }
            }
            if (!found_embedded)
            {
                code.Str("Wx::Animation.new");
            }
        }
        else
        {
            // AddRubyConstant maps this to Wx::NULL_ANIMATION (wxRuby3 defines it).
            code.Add("wxNullAnimation");
        }
        code.PosSizeFlags();
    }
    else
    {
        // The generic version is required to display .ANI files on wxGTK.
        bool use_generic_version =
            (code.node()->as_string(prop_animation).contains(".ani", wxue::CASE::either) ||
             code.node()->as_string(prop_subclass).starts_with("wxGeneric"));
        code.AddAuto().NodeName().CreateClass(use_generic_version);
        code.ValidParentName()
            .Comma()
            .as_string(prop_id)
            .Comma()
            .Add("wxNullAnimation")
            .CheckLineLength();
        code.PosSizeFlags();
    }

    // The inactive bitmap and the animation itself are materialized from an image/embedded file, and
    // every kwxFFI SetInactiveBitmap / SetAnimation takes a wrapper bitmap or animation handle that
    // no lane can build from a property string. Emitting the bare member call would produce a
    // no-argument call the wrapper does not declare, so both are C++/Python/Ruby only.
    if (!code.is_ffi() && code.HasValue(prop_inactive_bitmap))
    {
        code.Eol(eol_if_needed).NodeName().Function("SetInactiveBitmap(");
        if (code.is_cpp())
        {
            wxue::string bundle_code;
            GenerateBundleCode(code.node()->as_string(prop_inactive_bitmap), bundle_code);
            code.CheckLineLength(bundle_code.size());
            code += bundle_code;
        }
        else if (code.is_python())
        {
            bool is_list_created = PythonBitmapList(code, prop_inactive_bitmap);
            if (is_list_created)
            {
                code += "wx.BitmapBundle.FromBitmaps(bitmaps)";
            }
            else
            {
                code.Bundle(prop_inactive_bitmap);
            }
        }
        else if (code.is_ruby())
        {
            code.Bundle(prop_inactive_bitmap);
        }
        code.EndFunction();
    }

    if (!code.is_ffi() && code.HasValue(prop_animation))
    {
        code.Eol().OpenBrace();
        if (code.is_cpp())
        {
            code += "auto ";
        }

        wxue::ViewVector parts(code.node()->as_string(prop_animation), ';');
        if (code.is_cpp())
        {
            code.Str("animate = ").NodeName().Function("CreateAnimation(").EndFunction();
            wxue::string name(parts[IndexImage].filename());
            name.remove_extension();
            name.LeftTrim();
            if (parts[IndexType].starts_with("Embed"))
            {
                auto* embed = ProjectImages.GetEmbeddedImage(parts[IndexImage]);
                if (embed)
                {
                    name = "wxue_img::" + embed->base_image().array_name;
                }
            }

            code.Eol() << "wxueAnimation(" << name << ", sizeof(" << name << ")";
            code.Comma().Str("animate").EndFunction();

            if (Project.get_LangVersion(GenLang::cplusplus) >= CPP_WIDGETS_VERSION_3_3_0)
            {
                code.Eol()
                    .NodeName()
                    .Function("SetAnimation(")
                    .Str("wxAnimationBundle(animate)")
                    .EndFunction();
            }
            else
            {
                code.Eol().NodeName().Function("SetAnimation(animate").EndFunction();
            }
            code.CloseBrace();
        }
        else if (code.is_python())
        {
            code.Str("animate = ").NodeName().Function("CreateAnimation(").EndFunction();
            bool found_embedded = false;
            if (parts.size() > IndexImage)
            {
                if (const EmbeddedImage* embed = ProjectImages.GetEmbeddedImage(parts[IndexImage]);
                    embed)
                {
                    code.Eol()
                        .Str("stream = io.BytesIO(")
                        .Str(embed->base_image().array_name)
                        .Str(".GetData())");
                    code.Eol().Str("animate.Load(stream)");
                    found_embedded = true;
                }
            }
            if (!found_embedded)
            {
                wxue::string name(parts[IndexImage]);
                name.make_absolute();
                if (!name.file_exists())
                {
                    name = Project.ArtDirectory();
                    name.append_filename(parts[IndexImage]);
                    name.make_absolute();
                }
                auto form_path = MakePythonPath(code.node());
                name.make_relative(form_path);
                name.backslashestoforward();

                code.Eol().Str("animate.LoadFile(").QuotedString(name) += ")";
            }
            code.Eol().NodeName().Function("SetAnimation(animate").EndFunction().CloseBrace();
        }
        // wxRuby3 code is handled at the top of this function
    }

    return true;
}

bool AnimationGenerator::SettingsCode(Code& code)
{
    if (code.IsTrue(prop_play))
    {
        // Play() takes no argument, and GenFfiCall() requires at least one (Julia and Fortran place
        // the receiver inside the parenthesis), so the four spellings are emitted directly.
        if (code.is_fortran())
        {
            // wx_animation_ctrl_play() returns a logical, so the result is captured in the scratch
            // local the Fortran generator declares (wx_animation_ctrl.f90:132).
            code.Str("ignored_result = wx_animation_ctrl_play(").NodeName().Str(")");
        }
        else if (code.is_julia())
        {
            // play(obj) -- a Bool-returning free function, so it carries no `!`
            // (wxanimationctrl_gen.jl:79).
            code.Str("play(").NodeName().Str(")");
        }
        else
        {
            code.NodeName().Function("Play(").EndFunction();
        }
    }
    return true;
}

int AnimationGenerator::GenXrcObject(Node* node, pugi::xml_node& object, size_t xrc_flags)
{
    auto result = node->get_Parent()->is_Sizer() ? BaseGenerator::xrc_sizer_item_created :
                                                   BaseGenerator::xrc_updated;
    auto item = InitializeXrcObject(node, object);

    // wxGenericAnimationCtrl is required to display .ANI files on wxGTK. Since the other platforms
    // effectively use wxGenericAnimationCtrl any way (since there are no native implementations of
    // wxAnimationCtrl) this shouldn't make any difference for them.
    if (node->HasValue(prop_animation) &&
        node->as_string(prop_animation).contains(".gif", wxue::CASE::either))
    {
        GenXrcObjectAttributes(node, item, "wxAnimationCtrl");
    }
    else
    {
        GenXrcObjectAttributes(node, item, "wxGenericAnimationCtrl");
    }

    GenXrcStylePosSize(node, item);

    if (node->HasValue(prop_animation))
    {
        wxue::StringVector parts(node->as_string(prop_animation), ';', wxue::TRIM::both);
        ASSERT(parts.size() > 1)
        item.append_child("animation").text().set(parts[IndexImage]);
    }
    if (node->HasValue(prop_inactive_bitmap))
    {
        wxue::StringVector parts(node->as_string(prop_inactive_bitmap), ';', wxue::TRIM::both);
        ASSERT(parts.size() > 1)
        if (parts[IndexType].is_sameas("Art"))
        {
            wxue::StringVector art_parts(parts[IndexArtID], '|');
            auto bmp = item.append_child("inactive-bitmap");
            bmp.append_attribute("stock_id").set_value(art_parts[0]);
            bmp.append_attribute("stock_client").set_value(art_parts[1]);
        }
        else
        {
            item.append_child("inactive-bitmap").text().set(parts[IndexImage]);
        }
    }

    GenXrcWindowSettings(node, item);

    if (xrc_flags & xrc::add_comments)
    {
        GenXrcComments(node, item);
    }

    return result;
}

void AnimationGenerator::RequiredHandlers(Node* node, std::set<std::string>& handlers)
{
    handlers.emplace("wxAnimationCtrlXmlHandler");
    if (node->HasValue(prop_inactive_bitmap))
    {
        handlers.emplace("wxBitmapXmlHandler");
    }
}

bool AnimationGenerator::GetIncludes(Node* node, std::set<std::string>& set_src,
                                     std::set<std::string>& set_hdr, GenLang /* language */)
{
    InsertGeneratorInclude(node, "#include <wx/animate.h>", set_src, set_hdr);
    if ((node->HasValue(prop_animation) &&
         !node->as_string(prop_animation).contains(".gif", wxue::CASE::either)) ||
        node->as_string(prop_subclass).starts_with("wxGeneric"))
    {
        InsertGeneratorInclude(node, "#include <wx/generic/animate.h>", set_src, set_hdr);
    }

    return true;
}

bool AnimationGenerator::GetPythonImports(Node* /* node */, std::set<std::string>& set_imports)
{
    set_imports.insert("import wx.adv");
    set_imports.insert("import io");
    return true;
}
