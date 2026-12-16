# Generators

## Adding a new generator

- Add the declaration to one of the XML files.
- Add the generator class to gen_enums.cpp and gen_enums.h.
- Add any unique property types to gen_enums.cpp and gen_enums.h.
- Add the generator class to one of the files in generate/ or create a new file
- Add any required wxWidgets header file to gen_initialize.cpp
- Add the generator class name to the InitGenerators() in gen_initialize.cpp
- If the generator has a var_name property, and you want the default class access to be "none", then add the generator name to the lst_no_class_access list in node_init.cpp
- If the generator uses a new type, you will need to specify parents and children in the lstParentChild array in node_init.cpp.

While testing, you can use any existing image, and insert the control using the Edit menu's `Insert Widget` command. Once ready for release, then take the following steps:

- Create a new graphic for the class and add it to the `(images)` node in the **wxUiEditor.wxue** project.
- Add the name to bitmaps.cpp
- Change the name of the image in the XML declaration to match the shortname you created.
- If the control isn't part of a drop-down, add it to `RibbonPanelBase` in `wxUiEditor.wxue`. If it's part of a dropdown list of controls, add it to the matching drop-down menu in `wxUiEditor.wxue`.

## Generator code

The outer function that generates code does so by getting a pointer to the generator that can create that code, and then calling various functions in that generator. In most cases the `BaseGenerator` will return a value indicating no code was generated. The generator must override any functions where it needs to provide specific code generation.

A typical generator header file will look something like the following:

```c++
    wxObject* CreateMockup(Node* node, wxObject* parent) override;
    bool OnPropertyChange(wxObject* widget, Node* node, NodeProperty* prop) override;

    std::optional<ttlib::sview> CommonConstruction(Code& code) override;
    std::optional<ttlib::sview> CommonSettings(Code&) override;
    int GenXrcObject(Node*, pugi::xml_node& /* object */, size_t /* xrc_flags */) override;

    bool GetIncludes(Node* node, std::set<std::string>& set_src, std::set<std::string>& set_hdr) override;
    void RequiredHandlers(Node*, std::set<std::string>& /* handlers */) override;
```

- `CreateMockup` is required to display the object in the Mockup panel and any of the preview windows.
- `OnPropertyChange` is used if something specific needs to be done if a property is changed without recreating the object.
- `CommonConstruction` generates the code necessary to create the object in C++ or Python.
- `CommonSettings` generates code after the object has been constructed.
- `GenXrcObject` generates the XRC xml node for the object
- `GetIncludes` should add any required wxWidgets C++ header files that must be included to create the object.
- `RequiredHandlers` should return the XRC required handler for the object.

Look at base_generator.h to view all of the functions that can be called. Note that if a function in the base_generator.h header file does not define the return code in the header file itself, then it means there is a default definition in base_generator.cpp. In that case, if a generator needs to override this function, you should first look at the default definition to see if you need to first call the BaseGenerator version before adding to it with a generator-specific version.

## Expressing the six kwxFFI languages

A generator writes one `ConstructionCode(Code&)` and one `SettingsCode(Code&)`; it does not write
one per language. `BaseCodeGenerator::GenConstruction()` in
`src/generate/writers/gen_construction.cpp` walks the node tree, calls the node's
`ConstructionCode()` to emit the creation call, then calls `GenSettings()` to emit everything that
follows construction. The `Code` object carries the language, so the same body emits C++, Python,
Ruby, and all six kwxFFI languages (`fortran`, `go`, `julia`, `luajit`, `rust`, `typescript`).

Inside those bodies an FFI branch asks the role/naming layer rather than hard-coding a wrapper
member:

- `ffi_roles.h` — `IsFfiKnownRole()`, `GetFfiRoleOwner()`, `GetFfiClassName()`: the fixed role
  vocabulary, the wrapper class that owns a role, and the mapping from a pseudo node to the wx class
  that performs its operation.
- `ffi_names.h` — `GetFfiFormInfo()`, `SplitTokens()`/`JoinSnake()`/`JoinPascal()`,
  `MakeIdentifier()`, `NodeVarName()`, and the per-language form-variable and parent-reference
  helpers (`Get<Lang>FormVar()`, `Get<Lang>ParentRef()`).
- `LanguageTraits` call-form fields (`class_type_style`, `ctor_style`, `pointer_accessor`,
  `role_scope_qualifier`) plus `LanguageStrategy::ClassTypeName()`/`ConstructorName()`/
  `MethodCall()`: how a wx class becomes a wrapper type name, constructor symbol and method call.

### The `GetFfiHandledProps()` gate

A generator overrides `GetFfiHandledProps()` in `base_generator.h` to declare the properties its
`ConstructionCode()`/`SettingsCode()` bodies actually express in the six kwxFFI languages. Everything
not in that list is reported by `isLanguagePropSupported()`, written beside the emitted code as a
comment, and counted by `ReportKwxEvidenceDiagnostic()` in
`src/generate/writers/gen_construction.cpp`. An empty span declares nothing, so a generator that
has not been audited makes no claim rather than a false one. Keep this list truthful: a property
that is emitted but not declared makes the report lie in the other direction.

### Capability evidence

`C:/rwCode/rwKeyCode/.ttd/<lang>_surface.json` (the six binding-surface manifests, regenerated by
`kwxgen`/`kwxFFI`) is the only capability evidence. `LoadKwxEvidence()` in `kwx_evidence.h` reads the
directory holding them, and `--gen_supported`, the gap matrix and the conformance kit read the loaded
table. A class is evidenced only when its manifest declares it; nothing is hand-edited to claim a
pass, and there is no per-role evidence in a manifest.
