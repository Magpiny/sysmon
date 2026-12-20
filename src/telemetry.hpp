#pragma once

#include <sys/types.h>
#include <wx/arrstr.h>
#include <wx/string.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace sysmon::telemetry {

struct CpuSnapshot {
    int physical_cores{1};
    int logical_threads{1};
    double avg_mhz{0.0};
    double total_usage_pct{0.0};
    std::vector<double> per_core_pct;
    std::string model_name;
    std::string vendor_id;
    std::string architecture;
    std::string load_avg;
};

struct MemorySnapshot {
    std::uint64_t total_bytes{0};
    std::uint64_t available_bytes{0};
    std::uint64_t used_bytes{0};
    std::uint64_t cached_bytes{0};
    std::uint64_t free_bytes{0};
    std::uint64_t swap_total_bytes{0};
    std::uint64_t swap_used_bytes{0};
    double used_pct{0.0};
};

struct PrimaryDiskSnapshot {
    std::string disk_name;
    std::string vendor;
    std::string model;
    std::uint64_t capacity_bytes{0};
    std::uint64_t used_bytes{0};
    std::uint64_t free_bytes{0};
    double used_pct{0.0};
};

struct OsSnapshot {
    std::string distro_name;
    std::string os_id;
    std::string os_id_like;
    std::string os_logo;
    std::string kernel_release;
    std::string architecture;
    std::string desktop_env;
    std::string hostname;
    std::string username;
    long uptime_seconds{0};
};

struct BatterySnapshot {
    bool present{false};
    std::string sysfs_path;
    int percentage{0};
    int health_pct{100};
    int cycle_count{0};
    double energy_now_wh{0.0};
    double energy_full_wh{0.0};
    double energy_design_wh{0.0};
    double power_rate_w{0.0};
    double voltage_v{0.0};
    double voltage_min_design_v{0.0};
    std::string state{"Unknown"};
    std::string technology{"Unknown"};
    std::string capacity_level{"Unknown"};
    std::string vendor{"Unknown"};
    std::string model{"Unknown"};
    std::string serial{"Unknown"};
    std::string time_remaining{"N/A"};
};

struct ProcessInfo {
    long pid{0};
    wxString user;
    wxString name;
    double cpu_pct{0.0};
    double ram_pct{0.0};
    long long pss_kib{0};
    long long rss_kib{0};
    long long shared_kib{0};
    long long private_kib{0};
    bool has_pss{false};
    double cpu_time_seconds{0.0};
    wxString cpu_time;
    wxString command;
    int icon_index{-1};
};

struct ProcessListSnapshot {
    std::vector<ProcessInfo> processes;
    double system_cpu_pct{0.0};
    std::uint64_t mem_total_bytes{0};
    std::uint64_t mem_used_bytes{0};
    double mem_used_pct{0.0};
    bool has_cpu_delta{false};
};

struct NetworkSnapshot {
    bool online{false};
    std::string interface_name;
    std::string ip_address;
    std::string mac_address;
    std::string gateway;
    std::uint64_t tx_bytes{0};
    std::uint64_t rx_bytes{0};
    double upload_kbps{0.0};
    double download_kbps{0.0};
};

struct DisplaySnapshot {
    std::string desktop_env;
    unsigned display_count{0};
    std::string resolution;
    std::string screen_size_inches;
    std::string refresh_rate_hz;
    std::optional<int> color_depth;
    std::optional<int> brightness_pct;
    std::string manufacturer;
    std::string model;
};

struct StorageDeviceInfo {
    std::string name;
    std::string dev_path;
    std::string vendor;
    std::string model;
    std::string transport;
    std::string device_type;
    bool rotational{false};
    bool removable{false};
    std::uint64_t total_bytes{0};
    std::uint64_t used_bytes{0};
    std::uint64_t free_bytes{0};
    double used_pct{0.0};
    std::vector<std::string> mount_points;
    std::vector<std::string> fs_types;
};

struct AudioDeviceInfo {
    std::string name;
    std::string description;
    bool is_playback{true};
    unsigned int channels{0};
    unsigned int sample_rate{0};
    std::string sample_format;
};

struct MotherboardSnapshot {
    std::string vendor;
    std::string model;
    std::string version;
    std::string bios_version;
    std::string bios_date;
};

struct GpuSnapshot {
    std::string vendor{"Unknown"};
    std::string name{"Unknown"};
    std::string driver{"Unknown"};
    std::string vram{"Unknown"};
};

struct InstalledAppInfo {
    wxString name;
    wxString version;
    wxString description;
    wxString architecture;
    wxString licenses;
    wxString size;
    std::uint64_t size_bytes{0};
    wxString install_reason;
    wxString depends_on;
    wxString install_date;
    wxString url;
    wxString source_manager;
};

struct MountPointInfo {
    std::string device;
    std::string mount_point;
    std::string fs_type;
    std::uint64_t total_bytes{0};
    std::uint64_t used_bytes{0};
    std::uint64_t free_bytes{0};
    double used_pct{0.0};
};

struct DiskUsageNode {
    std::string id;
    std::string parent_id;
    std::string name;
    std::string full_path;
    std::uint64_t size_bytes{0};
    std::uint64_t item_count{0};
    int depth{0};
    bool is_dir{true};
};

struct DiskUsageScanResult {
    std::string root_path;
    std::uint64_t scanned_bytes{0};
    std::uint64_t fs_total_bytes{0};
    std::uint64_t fs_free_bytes{0};
    std::uint64_t total_items{0};
    std::uint64_t unreadable_dirs{0};
    bool permission_denied{false};
    bool cancelled{false};
    std::vector<DiskUsageNode> sunburst_nodes;
    std::vector<DiskUsageNode> direct_children;
};

// Stateful samplers for delta-based metrics
class CpuSampler {
public:
    CpuSnapshot Sample();

private:
    struct CoreTicks {
        unsigned long long idle{0};
        unsigned long long total{0};
    };
    CoreTicks m_prev_total{};
    std::vector<CoreTicks> m_prev_cores;
    bool m_initialized{false};

    // Cached static CPU identity (read once)
    bool m_static_loaded{false};
    int m_cached_physical_cores{1};
    int m_cached_logical_threads{1};
    std::string m_cached_model_name;
    std::string m_cached_vendor_id;
    std::string m_cached_architecture;
    std::vector<std::string> m_cpufreq_paths;
};

class ProcessSampler {
public:
    ProcessSampler();
    [[nodiscard]] ProcessListSnapshot Sample();

private:
    struct ProcTickEntry {
        unsigned long long starttime{0};
        unsigned long long total_ticks{0};
    };

    wxString ResolveUsername(uid_t uid);

    long m_clk_tck{100};
    long m_page_size{4096};
    unsigned long long m_prev_cpu_total{0};
    unsigned long long m_prev_cpu_idle{0};
    bool m_initialized{false};
    std::unordered_map<long, ProcTickEntry> m_prev_proc_ticks;
    std::unordered_map<uid_t, wxString> m_uid_cache;
};

class NetworkSampler {
public:
    NetworkSnapshot Sample();

private:
    std::uint64_t m_prev_tx{0};
    std::uint64_t m_prev_rx{0};
    std::string m_prev_iface;
    std::chrono::steady_clock::time_point m_prev_time{};
    bool m_initialized{false};
};

// Stateless telemetry queries
[[nodiscard]] MemorySnapshot ReadMemorySnapshot();
[[nodiscard]] PrimaryDiskSnapshot ReadPrimaryDiskSnapshot();
[[nodiscard]] OsSnapshot ReadOsSnapshot();
[[nodiscard]] long ReadUptimeSeconds();
[[nodiscard]] BatterySnapshot ReadBatterySnapshot(bool query_upower = true);
[[nodiscard]] std::vector<ProcessInfo> ReadProcessList();
[[nodiscard]] DisplaySnapshot ReadDisplaySnapshot();
[[nodiscard]] std::vector<StorageDeviceInfo> ReadStorageDevices();
[[nodiscard]] std::vector<AudioDeviceInfo> ReadAudioDevices();
[[nodiscard]] MotherboardSnapshot ReadMotherboardSnapshot();
[[nodiscard]] GpuSnapshot ReadGpuSnapshot();
[[nodiscard]] std::vector<InstalledAppInfo> ReadInstalledApps(wxString &detected_manager);
[[nodiscard]] std::vector<MountPointInfo> ReadRealMounts();

// Scans a directory/mount point into a 3-ring Sunburst tree (stays on same filesystem)
[[nodiscard]] DiskUsageScanResult ScanDiskUsage(const std::string &root_path,
                                                const std::atomic<bool> &cancel_flag);

}  // namespace sysmon::telemetry
