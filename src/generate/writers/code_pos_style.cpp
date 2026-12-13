/////////////////////////////////////////////////////////////////////////////
// Purpose:   Code::Pos()/Style() functions
// Author:    Ralph Walden
// Copyright: Copyright (c) 2022-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [06-29-2026]

#include "code.h"

#include "gen_common.h"  // GenGoWindowIdArg, GenGoWindowPosSizeStyleArgs
#include "mainframe.h"   // MainFrame class

#include "wxue_namespace/wxue_view_vector.h"  // wxue::ViewVector

Code& Code::Pos(GenEnum::PropName prop_name, int enable_dpi_scaling)
{
    const size_t cur_pos = size();
    wxPoint point = m_node->as_wxPoint(prop_name);
    const bool pos_scaling = is_ScalingEnabled(prop_pos, enable_dpi_scaling);

    if (m_node->as_string(prop_name).contains("d", wxue::CASE::either))
    {
        FAIL_MSG("Pos() should not be used with a string that contains 'd'");
        point = wxGetMainFrame()->getWindow()->ConvertDialogToPixels(point);
    }

    if (is_ruby())
    {
        if (m_node->as_wxPoint(prop_name) == wxDefaultPosition)
        {
            CheckLineLength((sizeof("pos=Wx::DEFAULT_POSITION") - 1));
            *this += "Wx::DEFAULT_POSITION";
            return *this;
        }

        if (pos_scaling)
        {
            CheckLineLength(sizeof(", from_DIP(Wx::Point.new(999, 999))"));
            FormFunction("FromDIP(");
            Class("Wx::Point.new(").itoa(point.x).Comma().itoa(point.y) << ')';
            *this += ')';
        }
        else
        {
            CheckLineLength(sizeof("Wx::Point.new(999, 999)"));
            Class("Wx::Point.new(").itoa(point.x).Comma().itoa(point.y) << ')';
        }

        if (m_auto_break && this->size() > m_break_at)
        {
            InsertLineBreak(cur_pos);
        }

        return *this;
    }

    // The following code is for non-Ruby languages

    if (m_node->as_wxPoint(prop_name) == wxDefaultPosition)
    {
        CheckLineLength((sizeof("DefaultPosition") - 1) + m_language_wxPrefix.size());
        *this << m_language_wxPrefix << "DefaultPosition";
        return *this;
    }

    if (pos_scaling)
    {
        if (is_cpp())
        {
            CheckLineLength(sizeof("FromDIP(wxPoint(999, 999))"));
        }
        else if (is_python())
        {
            CheckLineLength(sizeof("self.FromDIP(wxPoint(999, 999))"));
        }
        FormFunction("FromDIP(");
        Class("wxPoint(").itoa(point.x).Comma().itoa(point.y) << ')';
        *this += ')';
    }
    else
    {
        CheckLineLength(sizeof("wxPoint(999, 999)"));
        Class("wxPoint(").itoa(point.x).Comma().itoa(point.y) << ')';
    }
    if (m_auto_break && this->size() > m_break_at)
    {
        InsertLineBreak(cur_pos);
    }

    return *this;
}

Code& Code::PosSizeFlags(ScalingType enable_dpi_scaling, bool uses_def_validator,
                         wxue::string_view def_style)
{
    if (is_go())
    {
        // kwxFFI window factories take left/top/width/height/style as plain integers, so the
        // generic Pos()/WxSize()/Style() chain (which spells wx.Point/wxSize objects) does not
        // apply. The fixture's ConstructionCode() has already emitted the parent and the id.
        GenGoWindowPosSizeStyleArgs(*this, def_style.empty() ? "0" : def_style);
        EndFunction();
        return *this;
    }

    const bool pos_scaling = is_ScalingEnabled(prop_pos, enable_dpi_scaling);
    const bool size_scaling = is_ScalingEnabled(prop_size, enable_dpi_scaling);

    if (m_node->HasValue(prop_window_name))
    {
        // Window name is always the last parameter, so if it is specified, everything has to be
        // generated.
        Comma();
        Pos(prop_pos, pos_scaling).Comma().WxSize(prop_size, size_scaling).Comma();
        Style();
        if (uses_def_validator)
        {
            Comma().Add("wxDefaultValidator");
        }
        Comma();
        if (is_ruby())
        {
            *this += "name=";
        }
        QuotedString(prop_window_name).EndFunction();
        return *this;
    }

    // This could be done as a single if statement, but it is easier to read this way.
    bool style_needed = false;
    if ((m_node->HasValue(prop_style) && m_node->as_string(prop_style) != def_style))
    {
        style_needed = true;
    }
    else if (m_node->HasValue(prop_window_style))
    {
        style_needed = true;
    }
    else if (m_node->HasValue(prop_orientation) &&
             !m_node->as_string(prop_orientation).is_sameas("wxGA_HORIZONTAL") &&
             !m_node->as_string(prop_orientation).is_sameas("wxSL_HORIZONTAL"))
    {
        style_needed = true;
    }
    else if (m_node->HasValue(prop_tab_position) &&
             !m_node->as_string(prop_tab_position).is_sameas("wxBK_DEFAULT"))
    {
        style_needed = true;
    }
    else if (m_node->is_Gen(gen_wxRichTextCtrl) || m_node->is_Gen(gen_wxListView))
    {
        style_needed = true;
    }

    // Do we need a style and/or a default validator?
    if (style_needed)
    {
        Comma();
        Pos(prop_pos, pos_scaling).Comma().WxSize(prop_size, size_scaling).Comma().Style();
        if (!def_style.empty() && ends_with(def_style))
        {
            erase(size() - def_style.size());
            if (back() == '|')
            {
                pop_back();
            }
        }
    }
    else if (m_node->as_wxSize(prop_size) != wxDefaultSize)
    {
        Comma();
        Pos(prop_pos, pos_scaling).Comma().WxSize(prop_size, size_scaling);
    }
    else if (m_node->as_wxPoint(prop_pos) != wxDefaultPosition)
    {
        Comma();
        Pos(prop_pos, pos_scaling);
    }
    EndFunction();
    return *this;
}

Code& Code::PosSizeForceStyle(wxue::string_view force_style, bool uses_def_validator)
{
    if (m_node->HasValue(prop_window_name))
    {
        // Window name is always the last parameter, so if it is specified, everything has to be
        // generated.
        Comma();
        Pos().Comma().WxSize().Comma();
        Style(nullptr, force_style);
        if (uses_def_validator)
        {
            Comma().Add("wxDefaultValidator");
        }
        Comma();
        QuotedString(prop_window_name).EndFunction();
        return *this;
    }

    Comma();
    Pos().Comma().WxSize().Comma().Style(nullptr, force_style);

    EndFunction();
    return *this;
}

Code& Code::Style(const char* prefix, wxue::string_view force_style)
{
    // Lua has no bitwise-or operator, so its flag mask is a sum (`wx.EXPAND + wx.ALL`). The
    // LuaJIT emitter's own flag helpers already join with '+'; this shared path is what every
    // class that still goes through PosSizeFlags()/Style() uses, so it must agree.
    const std::string_view separator = is_luajit() ? " + " : "|";
    auto add_separator = [this, separator](bool& style_set)
    {
        if (style_set)
        {
            *this += separator;
        }
    };

    bool style_set = false;

    if (!force_style.empty())
    {
        Add(force_style);
        style_set = true;
    }

    // Add tab position style
    if (m_node->HasValue(prop_tab_position) &&
        !m_node->as_string(prop_tab_position).is_sameas("wxBK_DEFAULT"))
    {
        add_separator(style_set);
        style_set = true;
        as_string(prop_tab_position);
    }

    // Add orientation style
    if (m_node->HasValue(prop_orientation) &&
        !m_node->as_string(prop_orientation).is_sameas("wxGA_HORIZONTAL") &&
        !m_node->as_string(prop_orientation).is_sameas("wxSL_HORIZONTAL"))
    {
        add_separator(style_set);
        style_set = true;
        as_string(prop_orientation);
    }

    // Note that as_string() may break the line, so recalculate any time as_string() is called
    size_t cur_pos = size();

    if (m_node->is_Gen(gen_wxRichTextCtrl))
    {
        add_separator(style_set);
        style_set = true;
        AddConstant("wxRE_MULTILINE");
    }

    // Process style property
    if (m_node->HasValue(prop_style))
    {
        add_separator(style_set);

        if (prefix)
        {
            if (is_cpp())
            {
                *this += m_node->as_constant(prop_style, prefix);
            }
            else
            {
                const wxue::ViewVector multistr(m_node->as_constant(prop_style, prefix), "|",
                                                wxue::TRIM::both);
                bool is_first_piece = true;
                for (auto& iter: multistr)
                {
                    if (iter.empty())
                    {
                        continue;
                    }

                    // The separator belongs *between* pieces, not before the first one. The
                    // enclosing scope may already have set style_set for an earlier group (a tab
                    // position, say), and that group's separator was emitted above.
                    if (!is_first_piece)
                    {
                        *this += separator;
                    }
                    is_first_piece = false;

                    if (iter.is_sameprefix("wx"))
                    {
                        CheckLineLength(m_language_wxPrefix.size() + iter.size() - 2);
                        *this << m_language_wxPrefix << iter.substr(2);
                    }
                    else
                    {
                        *this += iter;
                    }
                }
            }
        }
        else
        {
            AddConstant(m_node->as_string(prop_style));
            cur_pos = size();
        }
        style_set = true;
    }

    if (m_node->HasValue(prop_window_style))
    {
        add_separator(style_set);
        style_set = true;
        AddConstant(m_node->as_string(prop_window_style));
        cur_pos = size();
    }

    if (m_node->is_Gen(gen_wxListView))
    {
        add_separator(style_set);
        style_set = true;
        as_string(prop_mode);
        cur_pos = size();
    }

    if (!style_set)
    {
        *this += "0";
    }

    if (m_auto_break && size() > m_break_at)
    {
        InsertLineBreak(cur_pos);
    }

    return *this;
}
