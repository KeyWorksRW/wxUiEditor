/////////////////////////////////////////////////////////////////////////////
// Purpose:   Check and launch the app generated for a language target
// Author:    Ralph Walden
// Copyright: Copyright (c) 2026 KeyWorks Software (Ralph Walden)
// License:   Apache License -- see ../../LICENSE
/////////////////////////////////////////////////////////////////////////////

// Maintainer-only tool. The recipes below only supply the default compile/run commands for the
// maintainer's machine; the commands are editable in the dialog and stored per project and
// language in wxConfig.

#include <algorithm>
#include <array>
#include <map>
#include <tuple>
#include <utility>

#include <wx/button.h>
#include <wx/choice.h>
#include <wx/config.h>
#include <wx/filename.h>
#include <wx/process.h>
#include <wx/textctrl.h>
#include <wx/tokenzr.h>
#include <wx/utils.h>

#include "verify_sample_dlg.h"

#include "gen_enums.h"        // PropName enumeration
#include "node.h"             // Node class
#include "project_handler.h"  // ProjectHandler class
#include "wxue_namespace/wxue_string.h"

struct SampleRecipe
{
    const char* label;         // shown in the wxChoice
    const char* extension;     // e.g. ".ts", used to match the form's language file property
    const char* entry_file;    // runnable entry script, relative to the repository root
    const char* checker_exe;   // empty string when there is no checker
    const char* checker_args;  // file arguments are relative to the repository root
    const char* runner_exe;    // PATH tool name (deno, cargo) or path relative to the repo root
    const char* runner_args;   // file arguments are relative to the repository root
    GenLang lang;              // selects the form property that anchors the repository root
};

// These are the commands each language repo's tests/drive_quick.ps1 "$Spec" table uses -- that
// file is the source of truth, so do not "simplify" them here:
//   - luajit is NOT on PATH on this machine; each repo ships bin/Release/kwxlua.exe.
//   - Go's go build/go run need the CGO_CFLAGS/CGO_LDFLAGS that build_quick.cmd sets, so the
//     already-built bin/Debug/quick.exe is launched instead.
//   - Rust has no Cargo.toml at the repo root, hence --manifest-path.
//   - Python and Ruby are launched directly from the generated module (quick_mainframe.py /
//     quick_mainframe.rb); the hand-written App bootstrap sits below the "End of generated code"
//     marker, so each generated module is runnable on its own.
// For the other languages the hand-written quick_main.* entry file is what calls main; their
// generated quick_mainframe.* / quick_dlg.* form modules only define functions, so launching one of
// those would open no window.
//
// These entries only supply the default commands: the dialog lets the user edit them, and the
// values are stored per project and language in wxConfig. The default CWD is always the project
// directory -- the user edits it when a command needs another directory.
static const std::array<SampleRecipe, 8> s_recipes = { {
    { .label = "TypeScript",
      .extension = ".ts",
      .entry_file = "tests/quick/quick_main.ts",
      .checker_exe = "deno",
      .checker_args = "check tests/quick/quick_main.ts",
      .runner_exe = "bin/Release/kwxts.exe",
      .runner_args = "tests/quick/quick_main.ts",
      .lang = GenLang::typescript },
    { .label = "Python",
      .extension = ".py",
      .entry_file = "python/quick_mainframe.py",
      .checker_exe = "python",
      .checker_args = "-m py_compile python/quick_mainframe.py",
      .runner_exe = "python",
      .runner_args = "python/quick_mainframe.py",
      .lang = GenLang::python },
    { .label = "Ruby",
      .extension = ".rb",
      .entry_file = "ruby/quick_mainframe.rb",
      .checker_exe = "ruby",
      .checker_args = "-c ruby/quick_mainframe.rb",
      .runner_exe = "ruby",
      .runner_args = "ruby/quick_mainframe.rb",
      .lang = GenLang::ruby },
    { .label = "LuaJIT",
      .extension = ".lua",
      .entry_file = "tests/quick/quick_main.lua",
      .checker_exe = "",
      .checker_args = "",
      .runner_exe = "bin/Release/kwxlua.exe",
      .runner_args = "tests/quick/quick_main.lua",
      .lang = GenLang::luajit },
    { .label = "Fortran",
      .extension = ".f90",
      .entry_file = "tests/quick/quick_main.f90",
      .checker_exe = "",
      .checker_args = "",
      .runner_exe = "bin/Debug/quick_main.exe",
      .runner_args = "",
      .lang = GenLang::fortran },
    { .label = "Go",
      .extension = ".go",
      .entry_file = "tests/quick/quick_main.go",
      .checker_exe = "",
      .checker_args = "",
      .runner_exe = "bin/Debug/quick.exe",
      .runner_args = "",
      .lang = GenLang::go },
    { .label = "Rust",
      .extension = ".rs",
      .entry_file = "tests/quick/quick_main.rs",
      .checker_exe = "cargo",
      .checker_args = "check --quiet --manifest-path tests/quick/Cargo.toml",
      .runner_exe = "cargo",
      .runner_args = "run --quiet --manifest-path tests/quick/Cargo.toml",
      .lang = GenLang::rust },
    { .label = "Julia",
      .extension = ".jl",
      .entry_file = "tests/quick/quick_main.jl",
      .checker_exe = "",
      .checker_args = "",
      .runner_exe = "julia",
      .runner_args = "--startup-file=no tests/quick/quick_main.jl",
      .lang = GenLang::julia },
} };

// How often the redirected stdout/stderr pipes of the running app are drained into the log.
constexpr int OUTPUT_POLL_MS = 100;

static PropName GetEntryFileProp(GenLang lang)
{
    static const std::map<GenLang, PropName> lang_file_prop_map = {
        { GenLang::python, prop_python_file },   { GenLang::ruby, prop_ruby_file },
        { GenLang::fortran, prop_fortran_file }, { GenLang::go, prop_go_file },
        { GenLang::julia, prop_julia_file },     { GenLang::luajit, prop_lua_file },
        { GenLang::rust, prop_rust_file },       { GenLang::typescript, prop_typescript_file },
    };

    const std::map<GenLang, PropName>::const_iterator iter = lang_file_prop_map.find(lang);
    return (iter == lang_file_prop_map.end()) ? prop_python_file : iter->second;
}

// wxExecute takes the command as one string, so any path containing spaces must be quoted.
// Find the form node that owns the language's file property. These properties live on form
// nodes (see ProjectHandler::GetBaseFilename), not on the project node.
static const Node* FindFormNodeWithFileProp(Node* node, PropName prop, const wxString& extension)
{
    if (!node)
    {
        return nullptr;
    }

    if (node->HasValue(prop))
    {
        const wxString value = node->as_string(prop).wx();
        if (!value.empty() && value.EndsWith(extension))
        {
            return node;
        }
    }

    for (auto& child: node->get_ChildNodePtrs())
    {
        if (const Node* found = FindFormNodeWithFileProp(child.get(), prop, extension))
        {
            return found;
        }
    }

    return nullptr;
}

static wxString QuoteIfNeeded(const wxString& text)
{
    if (text.Contains(" ") && !text.StartsWith("\""))
    {
        return "\"" + text + "\"";
    }

    return text;
}

// Resolves a path that a recipe writes relative to a base directory.
static wxString ResolveRelativePath(const wxString& base_dir, const wxString& path)
{
    wxFileName full_path(path);
    full_path.MakeAbsolute(base_dir);
    full_path.Normalize(wxPATH_NORM_DOTS | wxPATH_NORM_ABSOLUTE);
    return full_path.GetFullPath();
}

// The repository root is the directory holding build_quick.cmd. A form's language file property
// points into that repo (e.g. ../kwxTypeScript/tests/quick/quick_mainframe.ts), which is the only
// anchor that works for every language -- the output-folder properties are per-project or
// per-folder and may be left unset, while a path-qualified file property always resolves against
// the project file's directory.
static wxString FindRepoRoot(const wxString& start_dir)
{
    constexpr int MAX_ANCESTOR_LEVELS = 3;

    wxFileName dir_path = wxFileName::DirName(start_dir);
    for (int level = 0; level < MAX_ANCESTOR_LEVELS; ++level)
    {
        const wxString candidate =
            dir_path.GetPath(wxPATH_GET_VOLUME | wxPATH_GET_SEPARATOR) + "build_quick.cmd";
        if (wxFileName::FileExists(candidate))
        {
            return dir_path.GetPath(wxPATH_GET_VOLUME);
        }

        // A drive root has no parent directory left to strip.
        if (dir_path.GetDirCount() == 0)
        {
            break;
        }
        dir_path.RemoveLastDir();
    }

    return wxEmptyString;
}

struct SampleTarget
{
    wxString repo_root;  // empty when the target could not be resolved
    wxString reason;     // one-line explanation, set only when repo_root is empty
};

static SampleTarget ResolveSampleTarget(const SampleRecipe& recipe)
{
    const PropName prop = GetEntryFileProp(recipe.lang);
    const Node* form = FindFormNodeWithFileProp(Project.get_ProjectNode(), prop, recipe.extension);
    const wxString property_value = (form != nullptr) ? form->as_string(prop).wx() : wxString();
    if (property_value.empty())
    {
        return { .repo_root = wxEmptyString,
                 .reason = wxString::Format(
                     "error: no form names a \"%s\" file, so the sample repository is unknown",
                     recipe.extension) };
    }

    wxFileName file_path(property_value);
    file_path.MakeAbsolute(Project.get_ProjectPath().wx());
    file_path.Normalize(wxPATH_NORM_DOTS | wxPATH_NORM_ABSOLUTE);
    const wxString file_dir = file_path.GetPath(wxPATH_GET_VOLUME | wxPATH_GET_SEPARATOR);

    wxString repo_root = FindRepoRoot(file_dir);
    if (repo_root.empty())
    {
        // The Python and Ruby generated modules live in subdirectories of the project directory
        // itself, and that directory carries no build_quick.cmd -- so the project directory is the
        // repository root for them. A file outside the project directory means the project is
        // genuinely misconfigured.
        const wxString project_dir = Project.get_ProjectPath().wx();
        wxFileName project_path(project_dir, wxEmptyString);
        project_path.MakeAbsolute();
        if (file_path.GetPath(wxPATH_GET_VOLUME)
                .StartsWith(project_path.GetPath(wxPATH_GET_VOLUME)))
        {
            repo_root = project_dir;
        }
        else
        {
            return { .repo_root = wxEmptyString,
                     .reason = wxString::Format(
                         "error: no sample repository (build_quick.cmd) above %s resolved from "
                         "the form's %s file property",
                         file_dir, wxString(recipe.label)) };
        }
    }

    if (recipe.entry_file[0] != 0)
    {
        const wxString entry_path = ResolveRelativePath(repo_root, recipe.entry_file);
        if (!wxFileName::FileExists(entry_path))
        {
            return { .repo_root = wxEmptyString,
                     .reason =
                         wxString::Format("error: sample entry file not found: %s", entry_path) };
        }
    }

    return { .repo_root = repo_root, .reason = wxEmptyString };
}

// A bare executable name (deno, julia, cargo) is resolved through PATH; anything containing a path
// separator is relative to the repository root.
static wxString ResolveExecutable(const wxString& repo_root, const wxString& executable)
{
    if (!executable.Contains("/") && !executable.Contains("\\"))
    {
        return executable;
    }

    return ResolveRelativePath(repo_root, executable);
}

static wxString BuildArgumentList(const wxString& repo_root, const wxString& args)
{
    wxString argument_list;
    wxStringTokenizer tokenizer(args, " ", wxTOKEN_STRTOK);
    while (tokenizer.HasMoreTokens())
    {
        const wxString token = tokenizer.GetNextToken();
        wxString argument = token;
        if (argument.Contains("/") || argument.Contains("\\"))
        {
            argument = ResolveRelativePath(repo_root, argument);
        }

        if (!argument_list.empty())
        {
            argument_list += " ";
        }
        argument_list += QuoteIfNeeded(argument);
    }

    return argument_list;
}

static wxString BuildCommand(const wxString& repo_root, const wxString& executable,
                             const wxString& args)
{
    wxString command = QuoteIfNeeded(ResolveExecutable(repo_root, executable));
    const wxString argument_list = BuildArgumentList(repo_root, args);
    if (!argument_list.empty())
    {
        command += " ";
        command += argument_list;
    }

    return command;
}

// The kwx language repositories live in directories named kwxRust, kwxGO, etc. An ancestor
// directory of the project file therefore identifies the language being verified.
static wxString FindLanguageFromAncestors()
{
    static const std::array<std::pair<const char*, const char*>, 6> s_ancestor_map = { {
        { "kwxRust", "Rust" },
        { "kwxGO", "GO" },
        { "kwxJulia", "Julia" },
        { "kwxLuaJIT", "LuaJIT" },
        { "kwxFortran", "Fortran" },
        { "kwxTypeScript", "TypeScript" },
    } };

    const wxString project_file = Project.get_ProjectFile().wx();
    if (project_file.empty())
    {
        return wxEmptyString;
    }

    const wxArrayString dirs = wxFileName(project_file).GetDirs();
    for (size_t index = dirs.GetCount(); index > 0; --index)
    {
        const wxString dir_name = dirs[index - 1];
        for (const auto& [ancestor, language]: s_ancestor_map)
        {
            if (dir_name.IsSameAs(ancestor, false))
            {
                return wxString(language);
            }
        }
    }

    return wxEmptyString;
}

VerifySampleDlg::VerifySampleDlg(wxWindow* parent) : VerifySampleBase(parent)
{
    // Offer only the languages the project generates -- get_GenerateLanguages() always includes
    // the code preference. XRC has no runnable app, so it is never listed.
    static const std::array<std::pair<const char*, GenLang>, 9> s_language_table = { {
        { "C++", GenLang::cplusplus },
        { "Fortran", GenLang::fortran },
        { "GO", GenLang::go },
        { "Julia", GenLang::julia },
        { "LuaJIT", GenLang::luajit },
        { "Python", GenLang::python },
        { "Ruby", GenLang::ruby },
        { "Rust", GenLang::rust },
        { "TypeScript", GenLang::typescript },
    } };

    const GenLang languages = Project.get_GenerateLanguages();
    for (const auto& [label, language]: s_language_table)
    {
        if ((languages & language) != 0)
        {
            m_languages.emplace_back(label);
        }
    }
    std::sort(m_languages.begin(), m_languages.end());
    if (m_languages.empty())
    {
        m_languages.emplace_back("C++");
    }

    for (const wxString& language: m_languages)
    {
        m_choice_lang->Append(language);
    }

    m_last_lang_selection = FindInitialSelection();
    m_choice_lang->SetSelection(m_last_lang_selection);

    // Populate the fields before the choice event is bound so the initial selection cannot save
    // blank values over the stored ones.
    LoadLanguageFields();

    // wxEVT_CLOSE_WINDOW is bound by the generated base class; wxEVT_END_PROCESS is not a dialog
    // event, so it must be bound here.
    Bind(wxEVT_END_PROCESS, &VerifySampleDlg::OnEndProcess, this);
    m_choice_lang->Bind(wxEVT_CHOICE, &VerifySampleDlg::OnLanguageChanged, this);

    m_output_timer.SetOwner(this);
    Bind(wxEVT_TIMER, &VerifySampleDlg::OnOutputTimer, this);

    // The Kill button is a local in the generated base class, so it has no member to reach.
    m_btn_kill = wxDynamicCast(wxWindow::FindWindowByLabel("Kill", this), wxButton);

    UpdateAppName();
    UpdateKillButton();
}

VerifySampleDlg::~VerifySampleDlg()
{
    m_output_timer.Stop();

    if (m_app_pid != 0)
    {
        // The dialog can be destroyed without going through OnClose (e.g. when the main frame
        // closes), so the app and its shell must not outlive the dialog.
        std::ignore = wxProcess::Kill(static_cast<int>(m_app_pid), wxSIGKILL, wxKILL_CHILDREN);
        m_app_pid = 0;
    }

    if (m_process)
    {
        // Detached wxProcess deletes itself when the app terminates, so no dangling pointer can
        // be used after this dialog is gone.
        m_process->Detach();
        m_process = nullptr;
    }
}

wxString VerifySampleDlg::GetCurrentLanguage() const
{
    return m_choice_lang->GetStringSelection();
}

wxString VerifySampleDlg::GetConfigBasePath(const wxString& language) const
{
    const wxString project_file = Project.get_ProjectFile().wx();
    if (project_file.empty() || language.empty())
    {
        return wxEmptyString;
    }

    // djb2 hash of the lowercased full project path, so every project gets its own settings.
    const wxString lower_path = project_file.Lower();
    size_t hash = 5381;
    for (const wxUniChar character: lower_path)
    {
        hash = ((hash << 5) + hash) ^ static_cast<size_t>(character.GetValue());
    }

    return wxString::Format("/verify_app/%zu/%s", hash, language);
}

int VerifySampleDlg::IndexOfLanguage(const wxString& language) const
{
    for (size_t index = 0; index < m_languages.size(); ++index)
    {
        if (m_languages[index] == language)
        {
            return static_cast<int>(index);
        }
    }

    return -1;
}

int VerifySampleDlg::FindInitialSelection() const
{
    if (m_languages.empty())
    {
        return 0;
    }

    const int ancestor_selection = IndexOfLanguage(FindLanguageFromAncestors());
    if (ancestor_selection != -1)
    {
        return ancestor_selection;
    }

    const int preference_selection = IndexOfLanguage(Project.as_string(prop_code_preference).wx());
    if (preference_selection != -1)
    {
        return preference_selection;
    }

    return 0;
}

void VerifySampleDlg::LoadLanguageFields()
{
    const wxString language = GetCurrentLanguage();
    wxString compile_command;
    wxString cwd_command;
    wxString run_command;

    wxConfigBase* config = wxConfig::Get();
    const wxString base_path = GetConfigBasePath(language);
    bool has_stored_values = false;
    if (config && !base_path.empty())
    {
        has_stored_values = config->Exists(base_path + "/compile_command") ||
                            config->Exists(base_path + "/cwd") ||
                            config->Exists(base_path + "/run_command");
    }

    if (has_stored_values)
    {
        config->Read(base_path + "/compile_command", &compile_command, wxEmptyString);
        config->Read(base_path + "/cwd", &cwd_command, wxEmptyString);
        config->Read(base_path + "/run_command", &run_command, wxEmptyString);
    }
    else
    {
        // The default CWD is always the project file's directory; the user edits it when a
        // command needs a different directory.
        cwd_command = Project.get_ProjectPath().wx();

        const SampleRecipe* recipe = nullptr;
        for (const SampleRecipe& candidate: s_recipes)
        {
            if (language == candidate.label)
            {
                recipe = &candidate;
                break;
            }
        }

        if (recipe)
        {
            const SampleTarget target = ResolveSampleTarget(*recipe);
            if (target.repo_root.empty())
            {
                // A failed resolution leaves all three fields empty; UpdateAppName() displays
                // the reason.
                cwd_command.clear();
            }
            else
            {
                if (recipe->checker_exe[0] != 0)
                {
                    compile_command =
                        BuildCommand(target.repo_root, recipe->checker_exe, recipe->checker_args);
                }
                run_command =
                    BuildCommand(target.repo_root, recipe->runner_exe, recipe->runner_args);
            }
        }
        // "C++" has no recipe: compile and run stay empty, CWD is the project directory.
    }

    m_text_compile->SetValue(compile_command);
    m_text_cwd->SetValue(cwd_command);
    m_text_run->SetValue(run_command);
}

void VerifySampleDlg::SaveLanguageFields()
{
    const wxString language = (m_last_lang_selection >= 0 &&
                               static_cast<size_t>(m_last_lang_selection) < m_languages.size()) ?
                                  m_languages[static_cast<size_t>(m_last_lang_selection)] :
                                  GetCurrentLanguage();
    const wxString base_path = GetConfigBasePath(language);
    if (base_path.empty())
    {
        return;
    }

    wxConfigBase* config = wxConfig::Get();
    if (!config)
    {
        return;
    }

    config->Write(base_path + "/compile_command", m_text_compile->GetValue());
    config->Write(base_path + "/cwd", m_text_cwd->GetValue());
    config->Write(base_path + "/run_command", m_text_run->GetValue());
    config->Flush();
}

void VerifySampleDlg::AppendLog(const wxString& text)
{
    m_log->AppendText(text);
    m_log->AppendText("\n");
}

void VerifySampleDlg::UpdateKillButton()
{
    if (m_btn_kill)
    {
        m_btn_kill->Enable(m_app_pid != 0);
    }
}

void VerifySampleDlg::TerminateApp()
{
    if (m_app_pid == 0)
    {
        return;
    }

    const long pid = m_app_pid;

    m_output_timer.Stop();

    // wxKILL_CHILDREN is required: a console app such as python.exe owns its console window
    // (hosted by conhost.exe) as a child process, so killing only the app leaves the shell
    // window open.
    const wxKillError kill_result =
        wxProcess::Kill(static_cast<int>(pid), wxSIGKILL, wxKILL_CHILDREN);
    if (kill_result == wxKILL_OK)
    {
        AppendLog(wxString::Format("terminated app and shell (pid %ld)", pid));
    }
    else
    {
        AppendLog(wxString::Format("wxKill failed for app pid %ld (error %d)", pid,
                                   static_cast<int>(kill_result)));
    }

    // The app may have written output right before it was killed.
    DrainRemainingOutput();

    if (m_process)
    {
        // Kill() never delivers wxEVT_END_PROCESS, so this object's notification was not processed
        // by us. Per wxProcess ownership rules we must Detach() and let it delete itself --
        // deleting it here would be a double free.
        m_process->Detach();
        m_process = nullptr;
    }

    m_app_pid = 0;
    UpdateKillButton();
}

void VerifySampleDlg::OnOutputTimer(wxTimerEvent& /* event */)
{
    std::ignore = ReadProcessOutput();
}

bool VerifySampleDlg::ReadProcessOutput()
{
    if (!m_process)
    {
        return false;
    }

    std::array<char, 4096> buffer {};
    bool read_any = false;

    // Bound the work per poll so an app that streams output cannot starve the UI -- the next
    // timer tick picks up whatever is left.
    constexpr size_t MAX_READS_PER_POLL = 16;
    for (size_t read_count = 0; read_count < MAX_READS_PER_POLL; ++read_count)
    {
        bool read_something = false;

        // IsInputAvailable()/IsErrorAvailable() use PeekNamedPipe, so the Read() calls below
        // cannot block waiting for data that has not been written yet.
        if (m_process->IsInputAvailable())
        {
            const size_t bytes_read =
                m_process->GetInputStream()->Read(buffer.data(), buffer.size()).LastRead();
            if (bytes_read != 0)
            {
                m_stdout_buffer.append(buffer.data(), bytes_read);
                DrainOutputBuffer(m_stdout_buffer, false);
                read_something = true;
            }
        }

        if (m_process->IsErrorAvailable())
        {
            const size_t bytes_read =
                m_process->GetErrorStream()->Read(buffer.data(), buffer.size()).LastRead();
            if (bytes_read != 0)
            {
                m_stderr_buffer.append(buffer.data(), bytes_read);
                DrainOutputBuffer(m_stderr_buffer, true);
                read_something = true;
            }
        }

        if (!read_something)
        {
            break;
        }
        read_any = true;
    }

    return read_any;
}

void VerifySampleDlg::DrainRemainingOutput()
{
    // A poll is bounded so a live app cannot starve the UI, but once the app has exited the pipe
    // may still hold more than one poll's worth -- a long Julia or Deno stack trace, for example.
    // Keep draining until the pipe is empty, with a hard cap so a grandchild that inherited the
    // write handle cannot spin this loop forever.
    constexpr int MAX_DRAIN_PASSES = 64;
    for (int pass = 0; pass < MAX_DRAIN_PASSES; ++pass)
    {
        if (!ReadProcessOutput())
        {
            break;
        }
    }

    FlushOutputBuffers();
}

void VerifySampleDlg::DrainOutputBuffer(std::string& buffer, bool is_stderr)
{
    // Only whole lines are logged: a read can end in the middle of a line, and the remainder has to
    // stay buffered until its newline arrives.
    size_t newline_pos = buffer.find('\n');
    while (newline_pos != std::string::npos)
    {
        std::string line = buffer.substr(0, newline_pos);
        buffer.erase(0, newline_pos + 1);
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        LogOutputLine(is_stderr, line);
        newline_pos = buffer.find('\n');
    }
}

void VerifySampleDlg::LogOutputLine(bool is_stderr, const std::string& line)
{
    const wxString text = wxString::FromUTF8(line);
    const wxString prefix = is_stderr ? wxString("err: ") : wxString("out: ");
    m_output_seen = true;
    AppendLog(prefix + text);
}

void VerifySampleDlg::FlushOutputBuffers()
{
    // A final write may not have been newline-terminated, so emit whatever is left.
    if (!m_stdout_buffer.empty())
    {
        LogOutputLine(false, m_stdout_buffer);
        m_stdout_buffer.clear();
    }

    if (!m_stderr_buffer.empty())
    {
        LogOutputLine(true, m_stderr_buffer);
        m_stderr_buffer.clear();
    }
}

void VerifySampleDlg::UpdateAppName()
{
    wxString run_command = m_text_run->GetValue();
    run_command.Trim(true).Trim(false);

    if (run_command.empty())
    {
        // When the recipe for the current language could not be resolved, its reason explains
        // why there is no default command.
        for (const SampleRecipe& recipe: s_recipes)
        {
            if (GetCurrentLanguage() != recipe.label)
            {
                continue;
            }

            const SampleTarget target = ResolveSampleTarget(recipe);
            if (target.repo_root.empty())
            {
                m_app_name->SetLabel(target.reason);
                Layout();
                return;
            }
            break;
        }

        m_app_name->SetLabel("no run command configured");
        Layout();
        return;
    }

    // Show the name of what will actually run: the last whitespace-separated token of the run
    // command is the launcher, its script, or the manifest passed to cargo.
    wxString token = run_command;
    const size_t space_pos = token.find_last_of(" \t");
    if (space_pos != wxString::npos)
    {
        token = token.Mid(space_pos + 1);
    }
    if (token.length() >= 2 && token.StartsWith("\"") && token.EndsWith("\""))
    {
        token = token.Mid(1, token.length() - 2);
    }

    const wxFileName token_path(token);
    wxString app_name = token_path.GetFullName();
    if (app_name == "Cargo.toml")
    {
        // cargo run --manifest-path <dir>/Cargo.toml runs the crate in <dir>.
        const wxArrayString dirs = token_path.GetDirs();
        if (!dirs.IsEmpty())
        {
            app_name = dirs.Last();
        }
    }
    if (app_name.empty())
    {
        app_name = "no run command configured";
    }

    m_app_name->SetLabel(app_name);
    Layout();
}

void VerifySampleDlg::OnLanguageChanged(wxCommandEvent& /* event */)
{
    const int new_selection = m_choice_lang->GetSelection();
    if (new_selection < 0 || static_cast<size_t>(new_selection) >= m_languages.size())
    {
        return;
    }

    // Store what is still in the fields under the previously selected language before loading
    // the new language's values.
    SaveLanguageFields();

    m_last_lang_selection = new_selection;
    LoadLanguageFields();
    UpdateAppName();
}

void VerifySampleDlg::OnCheck(wxCommandEvent& /* event */)
{
    wxString command = m_text_compile->GetValue();
    command.Trim(true).Trim(false);
    if (command.empty())
    {
        AppendLog(
            wxString::Format("no compile/check command configured for %s", GetCurrentLanguage()));
        return;
    }

    wxString working_dir = m_text_cwd->GetValue();
    if (working_dir.empty())
    {
        working_dir = Project.get_ProjectPath().wx();
    }

    m_log->Freeze();
    {
        const wxBusyCursor busy_cursor;

        wxExecuteEnv env;
        env.cwd = working_dir;

        // This is the only deadlock-free way to capture both streams synchronously. Note that
        // this blocks the UI while a slow checker runs (the first cargo check or go build can
        // take a while). A timeout would require the async wxProcess + wxTimer route instead.
        wxArrayString out;
        wxArrayString err;
        const long result_code =
            wxExecute(command, out, err, wxEXEC_SYNC | wxEXEC_HIDE_CONSOLE, &env);

        AppendLog(wxString::Format("check: %s", command));
        AppendLog(wxString::Format("cwd:   %s", working_dir));
        AppendLog(wxString::Format("exit:  %ld", result_code));

        if (out.IsEmpty() && err.IsEmpty())
        {
            AppendLog("(no output)");
        }
        for (const wxString& line: out)
        {
            AppendLog(line);
        }
        for (const wxString& line: err)
        {
            AppendLog("err: " + line);
        }
    }
    m_log->Thaw();
}

void VerifySampleDlg::OnRun(wxCommandEvent& /* event */)
{
    if (m_app_pid != 0)
    {
        AppendLog(wxString::Format("app pid %ld is already running", m_app_pid));
        return;
    }

    wxString command = m_text_run->GetValue();
    command.Trim(true).Trim(false);
    if (command.empty())
    {
        AppendLog(wxString::Format("no run command configured for %s", GetCurrentLanguage()));
        return;
    }

    wxString working_dir = m_text_cwd->GetValue();
    if (working_dir.empty())
    {
        working_dir = Project.get_ProjectPath().wx();
    }

    m_stdout_buffer.clear();
    m_stderr_buffer.clear();
    m_output_seen = false;

    wxExecuteEnv env;
    env.cwd = working_dir;

    m_process = new wxProcess(this);
    // Redirecting stdio makes the launcher's console output readable through GetInputStream() /
    // GetErrorStream(). Every launcher is a console process -- the python, ruby and
    // julia interpreters as well as the kwxts.exe and kwxlua.exe wrappers -- so without this the
    // diagnostic they print (an uncaught exception traceback, for example) dies with the console.
    m_process->Redirect();

    // wxEXEC_SHOW_CONSOLE is required: redirecting stdio makes wxWidgets add
    // STARTF_USESHOWWINDOW/SW_HIDE on MSW by default, which also hides the sample app's first
    // top-level window -- not just its console.
    m_app_pid = wxExecute(command, wxEXEC_ASYNC | wxEXEC_SHOW_CONSOLE, m_process, &env);
    if (m_app_pid == 0)
    {
        delete m_process;
        m_process = nullptr;
        AppendLog(wxString::Format("error: failed to launch: %s", command));
        return;
    }

    AppendLog(wxString::Format("launched pid %ld: %s", m_app_pid, command));
    AppendLog(wxString::Format("cwd: %s", env.cwd));
    UpdateKillButton();

    // Poll the redirected pipes so console output is shown while the app is still running.
    m_output_timer.Start(OUTPUT_POLL_MS);
}

void VerifySampleDlg::OnKill(wxCommandEvent& /* event */)
{
    if (m_app_pid == 0)
    {
        AppendLog("no app running");
        return;
    }

    TerminateApp();
}

void VerifySampleDlg::OnClose(wxCommandEvent& /* event */)
{
    SaveLanguageFields();

    // Closing the dialog must not leave the app or its console/shell window behind.
    TerminateApp();

    EndModal(wxID_CLOSE);
}

void VerifySampleDlg::OnCloseWindow(wxCloseEvent& event)
{
    SaveLanguageFields();

    // Closing the dialog must not leave the app or its console/shell window behind.
    TerminateApp();

    event.Skip();
}

void VerifySampleDlg::OnEndProcess(wxProcessEvent& event)
{
    const int pid = event.GetPid();
    const int exit_code = event.GetExitCode();

    m_output_timer.Stop();

    // Drain what the app wrote before terminating -- the streams close with the process, so
    // anything still buffered would otherwise be lost.
    DrainRemainingOutput();

    AppendLog(wxString::Format("app pid %d exited with %d", pid, exit_code));

    if (!m_output_seen)
    {
        // Distinguishes "the app printed nothing" from "capture is broken" -- a console app that
        // dies silently is a different problem than a missing redirect.
        AppendLog("(the app wrote nothing to stdout or stderr)");
    }

    // Processing wxEVT_END_PROCESS makes the handler responsible for deleting the wxProcess.
    if (m_process)
    {
        delete m_process;
        m_process = nullptr;
    }
    m_app_pid = 0;
    UpdateKillButton();
}
