#include "panels/apps_panel.hpp"

#include <wx/button.h>
#include <wx/clipbrd.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>

#include <algorithm>
#include <cctype>
#include <sstream>

namespace sysmon::panels {

namespace {

enum {
    ID_APP_DETAILS = wxID_HIGHEST + 600,
    ID_APP_COPY_NAME,
    ID_APP_OPEN_URL,
};

constexpr int kColUrl = 7;

bool IsHttpUrl(const wxString &url) {
    return url.StartsWith("http://") || url.StartsWith("https://");
}

std::string ToLowerAscii(std::string s) {
    for (char &c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::vector<std::string> SplitLowerTokens(const std::string &query_raw) {
    std::vector<std::string> tokens;
    std::istringstream iss(ToLowerAscii(query_raw));
    std::string tok;
    while (iss >> tok) {
        tokens.push_back(std::move(tok));
    }
    return tokens;
}

}  // namespace

// ============================================================================
// Virtual Installed Applications List Control (O(1) search & sort on 2,000+ pkgs)
// ============================================================================
class VirtualAppsListCtrl final : public wxListCtrl {
public:
    VirtualAppsListCtrl(wxWindow *parent, AppsPanel *owner)
        : wxListCtrl(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                     wxLC_REPORT | wxLC_VIRTUAL | wxLC_SINGLE_SEL | wxLC_HRULES | wxBORDER_NONE),
          m_owner(owner) {
        UpdateRowAttrs();
    }

    void UpdateRowAttrs() {
        const auto &pal = theme::Current();
        SetBackgroundColour(pal.card_bg);
        SetForegroundColour(pal.text_primary);
        m_even_attr.SetTextColour(pal.text_primary);
        m_even_attr.SetBackgroundColour(pal.card_bg);
        m_odd_attr.SetTextColour(pal.text_primary);
        m_odd_attr.SetBackgroundColour(pal.row_alt);
    }

protected:
    wxString OnGetItemText(long item, long column) const override {
        if (!m_owner || item < 0 ||
            static_cast<std::size_t>(item) >= m_owner->m_filtered_indices.size()) {
            return {};
        }
        const auto &a =
            m_owner->m_all_apps[m_owner->m_filtered_indices[static_cast<std::size_t>(item)]];
        switch (column) {
            case 0: return a.name;
            case 1: return a.version;
            case 2: return a.architecture;
            case 3: return a.size;
            case 4: return a.install_reason;
            case 5: return a.licenses;
            case 6: return a.depends_on;
            case 7: return a.url;
            case 8: return a.description;
            default: return {};
        }
    }

    wxListItemAttr *OnGetItemAttr(long item) const override {
        return (item % 2 == 1) ? &m_odd_attr : &m_even_attr;
    }

private:
    AppsPanel *m_owner{nullptr};
    mutable wxListItemAttr m_even_attr;
    mutable wxListItemAttr m_odd_attr;
};

AppsPanel::AppsPanel(wxWindow *parent)
    : wxPanel(parent, wxID_ANY), m_alive(std::make_shared<std::atomic<bool>>(true)) {
    BuildUi();
    ApplyTheme();
    Bind(wxEVT_CHAR_HOOK, &AppsPanel::OnCharHook, this);
    RefreshNow();
}

AppsPanel::~AppsPanel() {
    m_alive->store(false, std::memory_order_release);
    if (m_worker.joinable()) {
        m_worker.join();
    }
}

void AppsPanel::BuildUi() {
    auto *root = new wxBoxSizer(wxVERTICAL);

    auto *header_row = new wxBoxSizer(wxHORIZONTAL);
    m_header = new theme::HigPageHeader(
        this, "Installed Applications",
        "Browse packages with clickable URLs, install reasons, licenses, sizes, and dependencies");
    header_row->Add(m_header, 1, wxALIGN_CENTER_VERTICAL);
    m_summary = new wxStaticText(this, wxID_ANY, "Scanning packages...");
    m_summary->SetFont(theme::FontMono(10));
    header_row->Add(m_summary, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, FromDIP(16));
    root->Add(header_row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, FromDIP(24));
    root->AddSpacer(FromDIP(16));

    // Toolbar
    auto *toolbar = new wxBoxSizer(wxHORIZONTAL);
    m_search = new wxSearchCtrl(this, wxID_ANY, "", wxDefaultPosition, wxSize(FromDIP(360), -1),
                                wxTE_PROCESS_ENTER);
    m_search->SetFont(theme::FontBody(10));
    m_search->ShowSearchButton(true);
    m_search->ShowCancelButton(true);
    m_search->SetDescriptiveText(
        "Search packages (e.g. python, license:MIT, reason:explicit, dep:gtk)...");
    m_search->Bind(wxEVT_TEXT, [this](wxCommandEvent &) { RebuildFilteredView(); });
    m_search->Bind(wxEVT_SEARCHCTRL_SEARCH_BTN,
                   [this](wxCommandEvent &) { RebuildFilteredView(); });
    m_search->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent &) { RebuildFilteredView(); });
    m_search->Bind(wxEVT_SEARCHCTRL_CANCEL_BTN, [this](wxCommandEvent &) {
        m_search->Clear();
        RebuildFilteredView();
    });
    toolbar->Add(m_search, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(12));

    auto *btn_refresh = new wxButton(this, wxID_ANY, "Refresh packages");
    btn_refresh->SetFont(theme::FontBody(10));
    theme::StylePrimaryButton(btn_refresh);
    btn_refresh->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { RefreshNow(); });
    toolbar->Add(btn_refresh, 0);

    root->Add(toolbar, 0, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(24));
    root->AddSpacer(FromDIP(12));

    // Main Table Card
    m_card = new theme::HigCardPanel(this);
    m_list = new VirtualAppsListCtrl(m_card, this);
    m_list->SetFont(theme::FontBody(10));

    m_list->InsertColumn(0, "Package Name", wxLIST_FORMAT_LEFT, 180);
    m_list->InsertColumn(1, "Version", wxLIST_FORMAT_LEFT, 120);
    m_list->InsertColumn(2, "Arch", wxLIST_FORMAT_LEFT, 80);
    m_list->InsertColumn(3, "Size", wxLIST_FORMAT_RIGHT, 90);
    m_list->InsertColumn(4, "Install Reason", wxLIST_FORMAT_LEFT, 145);
    m_list->InsertColumn(5, "License", wxLIST_FORMAT_LEFT, 115);
    m_list->InsertColumn(6, "Dependencies", wxLIST_FORMAT_LEFT, 190);
    m_list->InsertColumn(7, "URL (Click to Open)", wxLIST_FORMAT_LEFT, 210);
    m_list->InsertColumn(8, "Description", wxLIST_FORMAT_LEFT, 250);

    m_list->Bind(wxEVT_LIST_COL_CLICK, &AppsPanel::OnColumnClick, this);
    m_list->Bind(wxEVT_LIST_ITEM_SELECTED, &AppsPanel::OnItemSelected, this);
    m_list->Bind(wxEVT_LIST_ITEM_ACTIVATED, &AppsPanel::OnItemActivated, this);
    m_list->Bind(wxEVT_LEFT_UP, &AppsPanel::OnListLeftUp, this);
    m_list->Bind(wxEVT_CONTEXT_MENU, &AppsPanel::OnContextMenu, this);

    m_card->Body()->Add(m_list, 1, wxEXPAND | wxTOP, 8);
    root->Add(m_card, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 14);

    // Bottom Clickable Inspector Strip
    m_inspector_card = new theme::HigCardPanel(this);
    auto *insp_row = new wxBoxSizer(wxHORIZONTAL);
    m_insp_meta = new wxStaticText(
        m_inspector_card, wxID_ANY,
        "Select any package above to inspect its full metadata or click its URL to open.");
    m_insp_meta->SetFont(theme::FontBody(10));
    insp_row->Add(m_insp_meta, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);

    m_insp_url = new wxHyperlinkCtrl(m_inspector_card, wxID_ANY, "", "");
    m_insp_url->SetFont(theme::FontSection(10));
    m_insp_url->Hide();
    insp_row->Add(m_insp_url, 0, wxALIGN_CENTER_VERTICAL);

    m_inspector_card->Body()->Add(insp_row, 0, wxEXPAND | wxTOP, 8);
    root->Add(m_inspector_card, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 24);

    SetSizer(root);
}

void AppsPanel::ApplyTheme() {
    const auto &p = theme::Current();
    SetBackgroundColour(p.canvas_bg);
    if (m_header) m_header->ApplyTheme();
    if (m_card) m_card->ApplyTheme();
    if (m_inspector_card) m_inspector_card->ApplyTheme();
    if (m_summary) m_summary->SetForegroundColour(p.accent);
    if (m_insp_meta) m_insp_meta->SetForegroundColour(p.text_secondary);
    if (m_insp_url) {
        m_insp_url->SetBackgroundColour(p.card_bg);
        m_insp_url->SetNormalColour(p.accent);
        m_insp_url->SetHoverColour(p.accent_soft);
        m_insp_url->SetVisitedColour(p.accent);
    }
    if (m_list) {
        m_list->UpdateRowAttrs();
        m_list->Refresh();
    }
    Refresh(true);
}

void AppsPanel::FocusSearch() {
    if (m_search) {
        m_search->SetFocus();
        m_search->SelectAll();
    }
}

void AppsPanel::OnCharHook(wxKeyEvent &evt) {
    if (evt.ControlDown() && (evt.GetKeyCode() == 'F' || evt.GetKeyCode() == 'f')) {
        FocusSearch();
        return;
    }
    if (evt.GetKeyCode() == WXK_ESCAPE && m_search && !m_search->GetValue().IsEmpty()) {
        m_search->Clear();
        RebuildFilteredView();
        return;
    }
    evt.Skip();
}

void AppsPanel::RefreshNow() {
    if (m_loading.exchange(true)) {
        return;
    }
    if (m_worker.joinable()) {
        m_worker.join();
    }
    m_summary->SetLabel("Loading packages...");
    auto alive = m_alive;
    m_worker = std::jthread([this, alive]() {
        wxString mgr;
        auto apps = telemetry::ReadInstalledApps(mgr);

        // Build lowercase search index off the UI thread so typing is zero-allocation
        std::vector<AppSearchIndex> index;
        index.reserve(apps.size());
        for (const auto &a : apps) {
            AppSearchIndex entry;
            entry.name_low = ToLowerAscii(a.name.ToStdString());
            entry.version_low = ToLowerAscii(a.version.ToStdString());
            entry.arch_low = ToLowerAscii(a.architecture.ToStdString());
            entry.reason_low = ToLowerAscii(a.install_reason.ToStdString());
            entry.license_low = ToLowerAscii(a.licenses.ToStdString());
            entry.depends_low = ToLowerAscii(a.depends_on.ToStdString());
            entry.url_low = ToLowerAscii(a.url.ToStdString());
            entry.desc_low = ToLowerAscii(a.description.ToStdString());
            index.push_back(std::move(entry));
        }

        if (!alive->load(std::memory_order_acquire)) {
            return;
        }
        CallAfter([this, alive, apps = std::move(apps), index = std::move(index), mgr]() mutable {
            if (!alive->load(std::memory_order_acquire)) {
                return;
            }
            m_all_apps = std::move(apps);
            m_search_index = std::move(index);
            m_manager_name = mgr;
            m_loading.store(false);
            RebuildFilteredView();
        });
    });
}

void AppsPanel::SortFilteredIndices() {
    std::stable_sort(m_filtered_indices.begin(), m_filtered_indices.end(),
                     [this](std::size_t ia, std::size_t ib) {
                         const auto &a = m_all_apps[ia];
                         const auto &b = m_all_apps[ib];
                         int cmp = 0;
                         switch (m_sort_col) {
                             case 0: cmp = a.name.CmpNoCase(b.name); break;
                             case 1: cmp = a.version.CmpNoCase(b.version); break;
                             case 2: cmp = a.architecture.CmpNoCase(b.architecture); break;
                             case 3:
                                 cmp = (a.size_bytes < b.size_bytes)
                                           ? -1
                                           : (a.size_bytes > b.size_bytes ? 1 : 0);
                                 break;
                             case 4: cmp = a.install_reason.CmpNoCase(b.install_reason); break;
                             case 5: cmp = a.licenses.CmpNoCase(b.licenses); break;
                             case 6: cmp = a.depends_on.CmpNoCase(b.depends_on); break;
                             case 7: cmp = a.url.CmpNoCase(b.url); break;
                             case 8: cmp = a.description.CmpNoCase(b.description); break;
                             default: break;
                         }
                         if (cmp == 0) {
                             cmp = a.name.CmpNoCase(b.name);
                             return cmp < 0;
                         }
                         return m_sort_asc ? (cmp < 0) : (cmp > 0);
                     });
}

void AppsPanel::RebuildFilteredView() {
    const std::vector<std::string> tokens = SplitLowerTokens(m_search->GetValue().ToStdString());
    m_filtered_indices.clear();
    m_filtered_indices.reserve(m_all_apps.size());

    for (std::size_t i = 0; i < m_all_apps.size(); ++i) {
        const auto &idx = m_search_index[i];
        bool match = true;
        for (const auto &tok : tokens) {
            if (tok.rfind("name:", 0) == 0) {
                const std::string_view val(tok.data() + 5, tok.size() - 5);
                if (!val.empty() && idx.name_low.find(val) == std::string::npos) {
                    match = false;
                    break;
                }
            } else if (tok.rfind("ver:", 0) == 0) {
                const std::string_view val(tok.data() + 4, tok.size() - 4);
                if (!val.empty() && idx.version_low.find(val) == std::string::npos) {
                    match = false;
                    break;
                }
            } else if (tok.rfind("arch:", 0) == 0) {
                const std::string_view val(tok.data() + 5, tok.size() - 5);
                if (!val.empty() && idx.arch_low.find(val) == std::string::npos) {
                    match = false;
                    break;
                }
            } else if (tok.rfind("license:", 0) == 0) {
                const std::string_view val(tok.data() + 8, tok.size() - 8);
                if (!val.empty() && idx.license_low.find(val) == std::string::npos) {
                    match = false;
                    break;
                }
            } else if (tok.rfind("reason:", 0) == 0) {
                const std::string_view val(tok.data() + 7, tok.size() - 7);
                if (!val.empty() && idx.reason_low.find(val) == std::string::npos) {
                    match = false;
                    break;
                }
            } else if (tok.rfind("dep:", 0) == 0) {
                const std::string_view val(tok.data() + 4, tok.size() - 4);
                if (!val.empty() && idx.depends_low.find(val) == std::string::npos) {
                    match = false;
                    break;
                }
            } else if (tok.rfind("url:", 0) == 0) {
                const std::string_view val(tok.data() + 4, tok.size() - 4);
                if (!val.empty() && idx.url_low.find(val) == std::string::npos) {
                    match = false;
                    break;
                }
            } else if (tok.rfind("desc:", 0) == 0) {
                const std::string_view val(tok.data() + 5, tok.size() - 5);
                if (!val.empty() && idx.desc_low.find(val) == std::string::npos) {
                    match = false;
                    break;
                }
            } else {
                if (idx.name_low.find(tok) == std::string::npos &&
                    idx.desc_low.find(tok) == std::string::npos &&
                    idx.version_low.find(tok) == std::string::npos &&
                    idx.arch_low.find(tok) == std::string::npos &&
                    idx.license_low.find(tok) == std::string::npos &&
                    idx.reason_low.find(tok) == std::string::npos &&
                    idx.depends_low.find(tok) == std::string::npos &&
                    idx.url_low.find(tok) == std::string::npos) {
                    match = false;
                    break;
                }
            }
        }
        if (match) {
            m_filtered_indices.push_back(i);
        }
    }

    SortFilteredIndices();

    m_list->SetItemCount(static_cast<long>(m_filtered_indices.size()));
    m_list->Refresh();

    m_summary->SetLabel(wxString::Format("%zu / %zu packages  (%s)", m_filtered_indices.size(),
                                         m_all_apps.size(), m_manager_name));
}

void AppsPanel::UpdateInspector(long row_idx) {
    if (row_idx < 0 || static_cast<std::size_t>(row_idx) >= m_filtered_indices.size()) {
        return;
    }
    const auto &a = m_all_apps[m_filtered_indices[static_cast<std::size_t>(row_idx)]];
    wxString deps = a.depends_on;
    if (deps.Length() > 110) {
        deps = deps.Left(107) + "...";
    }
    wxString summary;
    summary << a.name << " " << a.version
            << "   |   Arch: "
            << (a.architecture.IsEmpty() ? wxString("N/A") : a.architecture)
            << "   |   Size: " << (a.size.IsEmpty() ? wxString("N/A") : a.size)
            << "   |   Reason: "
            << (a.install_reason.IsEmpty() ? wxString("N/A") : a.install_reason)
            << "   |   License: " << (a.licenses.IsEmpty() ? wxString("N/A") : a.licenses) << "\n"
            << "Deps: " << (deps.IsEmpty() ? wxString("None") : deps);
    m_insp_meta->SetLabel(summary);

    if (IsHttpUrl(a.url)) {
        m_insp_url->SetLabel(a.url);
        m_insp_url->SetURL(a.url);
        m_insp_url->Show();
    } else {
        m_insp_url->Hide();
    }
    m_inspector_card->Layout();
    Layout();
}

void AppsPanel::OnColumnClick(wxListEvent &evt) {
    const int col = evt.GetColumn();
    if (col == m_sort_col) {
        m_sort_asc = !m_sort_asc;
    } else {
        m_sort_col = col;
        m_sort_asc = (col != 3);  // Default descending for Size, ascending for text columns
    }
    RebuildFilteredView();
}

void AppsPanel::OnItemSelected(wxListEvent &evt) {
    UpdateInspector(evt.GetIndex());
}

void AppsPanel::OnListLeftUp(wxMouseEvent &evt) {
    evt.Skip();
    int flags = 0;
    long subitem = -1;
    const long row = m_list->HitTest(evt.GetPosition(), flags, &subitem);
    if (row < 0 || static_cast<std::size_t>(row) >= m_filtered_indices.size()) {
        return;
    }
    // Check if the click landed inside the URL column
    int col_x = 0;
    for (int c = 0; c < kColUrl; ++c) {
        col_x += m_list->GetColumnWidth(c);
    }
    const int url_w = m_list->GetColumnWidth(kColUrl);
    const int click_x = evt.GetPosition().x + m_list->GetScrollPos(wxHORIZONTAL);
    if (click_x >= col_x && click_x <= col_x + url_w) {
        const wxString &url =
            m_all_apps[m_filtered_indices[static_cast<std::size_t>(row)]].url;
        if (IsHttpUrl(url)) {
            wxLaunchDefaultBrowser(url);
        }
    }
}

void AppsPanel::ShowSelectedDetails() {
    const long sel = m_list->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
    if (sel < 0 || static_cast<std::size_t>(sel) >= m_filtered_indices.size()) {
        return;
    }
    const auto &a = m_all_apps[m_filtered_indices[static_cast<std::size_t>(sel)]];
    const wxString dot = wxString::FromUTF8("  \xE2\x80\xA2  ");
    const wxString subtitle =
        wxString("Version ") + a.version + dot + a.architecture + dot + m_manager_name;

    const std::vector<theme::DetailRow> rows = {
        {"Installed Size", a.size, false},
        {"Install Date", a.install_date, false},
        {"Install Reason", a.install_reason, false},
        {"License", a.licenses, false},
        {"Homepage", a.url, true},
    };
    std::vector<theme::DetailBlock> blocks;
    if (!a.description.IsEmpty()) {
        blocks.push_back({"Description", a.description, false});
    }
    if (!a.depends_on.IsEmpty()) {
        blocks.push_back({"Dependencies", a.depends_on, true});
    }

    theme::ShowDetailDialog(this, "Package Details - " + a.name, a.name, subtitle, rows, blocks);
}

void AppsPanel::OnItemActivated(wxListEvent &) {
    ShowSelectedDetails();
}

void AppsPanel::OnContextMenu(wxContextMenuEvent &) {
    const long sel = m_list->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
    if (sel < 0 || static_cast<std::size_t>(sel) >= m_filtered_indices.size()) {
        return;
    }
    const auto &a = m_all_apps[m_filtered_indices[static_cast<std::size_t>(sel)]];

    wxMenu menu;
    menu.Append(ID_APP_DETAILS, "Package Details");
    menu.Append(ID_APP_COPY_NAME, "Copy Package Name");
    if (IsHttpUrl(a.url)) {
        menu.Append(ID_APP_OPEN_URL, "Open Project URL");
    }

    menu.Bind(wxEVT_MENU, [this](wxCommandEvent &) { ShowSelectedDetails(); }, ID_APP_DETAILS);
    menu.Bind(wxEVT_MENU,
              [name = a.name](wxCommandEvent &) {
                  if (wxTheClipboard->Open()) {
                      wxTheClipboard->SetData(new wxTextDataObject(name));
                      wxTheClipboard->Close();
                  }
              },
              ID_APP_COPY_NAME);
    menu.Bind(wxEVT_MENU,
              [url = a.url](wxCommandEvent &) { wxLaunchDefaultBrowser(url); },
              ID_APP_OPEN_URL);

    PopupMenu(&menu);
}

}  // namespace sysmon::panels
