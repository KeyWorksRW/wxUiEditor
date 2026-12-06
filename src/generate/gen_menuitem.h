/////////////////////////////////////////////////////////////////////////////
// Purpose:   Menu Item  Generator
// Author:    Ralph Walden
// Copyright: Copyright (c) 2020-2025 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////
// CR: [12-05-2026]

#pragma once

#include "base_generator.h"  // BaseGenerator -- Base Generator class

class MenuItemGenerator : public BaseGenerator
{
public:
    bool ConstructionCode(Code&) override;
    bool SettingsCode(Code&) override;
    auto GetFfiHandledProps() const -> std::span<const GenEnum::PropName> override;

    // Emits this menu item's variable name into code. A local name shared with another menu
    // item in the same form is disambiguated (menu_item, menu_item2, ...); a non-local menu
    // item keeps NodeName()'s member decoration (self./@).
    static Code& ItemName(Code& code, Node* node = nullptr);

    bool GetIncludes(Node* node, std::set<std::string>& set_src, std::set<std::string>& set_hdr,
                     GenLang /* language */) override;

    void ChangeEnableState(wxPropertyGridManager*, NodeProperty*) override;
    bool ModifyProperty(NodeProperty* prop, wxue::string_view value) override;

    int GenXrcObject(Node*, pugi::xml_node& /* object */, size_t /* xrc_flags */) override;
};
