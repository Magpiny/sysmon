#include "telemetry.hpp"
#include "test_framework.hpp"

#include <wx/init.h>

#include <chrono>
#include <cmath>
#include <thread>
#include <unistd.h>

using namespace sysmon;

SYSMON_TEST(NetworkSamplerDeltaRates) {
    telemetry::NetworkSampler sampler;
    const auto n1 = sampler.Sample();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    const auto n2 = sampler.Sample();

    EXPECT_TRUE(std::isfinite(n1.upload_kbps));
    EXPECT_TRUE(std::isfinite(n1.download_kbps));
    EXPECT_TRUE(std::isfinite(n2.upload_kbps));
    EXPECT_TRUE(std::isfinite(n2.download_kbps));
    EXPECT_GE(n2.upload_kbps, 0.0);
    EXPECT_GE(n2.download_kbps, 0.0);
    EXPECT_FALSE(n2.interface_name.empty());
}

SYSMON_TEST(ProcessListContainsSelf) {
    const auto procs = telemetry::ReadProcessList();
    EXPECT_FALSE(procs.empty());

    const long self_pid = static_cast<long>(::getpid());
    bool found_self = false;
    for (const auto &p : procs) {
        EXPECT_GE(p.cpu_pct, 0.0);
        EXPECT_LE(p.cpu_pct, 100.0);
        EXPECT_GE(p.ram_pct, 0.0);
        EXPECT_LE(p.ram_pct, 100.0);
        EXPECT_GE(p.pss_kib, 0LL);
        EXPECT_GE(p.rss_kib, 0LL);
        EXPECT_GE(p.shared_kib, 0LL);
        EXPECT_GE(p.private_kib, 0LL);
        EXPECT_GE(p.cpu_time_seconds, 0.0);
        if (p.pid == self_pid) {
            found_self = true;
            EXPECT_TRUE(p.pss_kib > 0);
            EXPECT_TRUE(p.rss_kib > 0);
            EXPECT_LE(p.pss_kib, p.rss_kib);
        }
    }
    EXPECT_TRUE(found_self);
}

SYSMON_TEST(ProcessSamplerDeltaCpuAndRamConsistency) {
    telemetry::ProcessSampler sampler;
    const auto s1 = sampler.Sample();
    EXPECT_FALSE(s1.has_cpu_delta);
    EXPECT_TRUE(s1.mem_total_bytes > 0);

    // Small busy-wait so kernel accounts at least a few ticks
    volatile std::uint64_t sink = 0;
    const auto start = std::chrono::steady_clock::now();
    while (std::chrono::steady_clock::now() - start < std::chrono::milliseconds(60)) {
        sink += 1;
    }
    (void)sink;

    const auto s2 = sampler.Sample();
    EXPECT_TRUE(s2.has_cpu_delta);
    EXPECT_GE(s2.system_cpu_pct, 0.0);
    EXPECT_LE(s2.system_cpu_pct, 100.0);
    EXPECT_GE(s2.mem_used_pct, 0.0);
    EXPECT_LE(s2.mem_used_pct, 100.0);

    double total_proc_cpu = 0.0;
    long long total_proc_pss_kib = 0;
    for (const auto &p : s2.processes) {
        EXPECT_TRUE(std::isfinite(p.cpu_pct));
        EXPECT_TRUE(std::isfinite(p.ram_pct));
        EXPECT_GE(p.cpu_pct, 0.0);
        EXPECT_LE(p.cpu_pct, 100.0);
        EXPECT_GE(p.ram_pct, 0.0);
        EXPECT_LE(p.ram_pct, 100.0);
        EXPECT_GE(p.pss_kib, 0LL);
        EXPECT_LE(p.pss_kib, p.rss_kib + 64LL);
        total_proc_cpu += p.cpu_pct;
        total_proc_pss_kib += p.pss_kib;
    }
    // Normalized to total CPU capacity, sum across all processes must stay within ~100%
    EXPECT_LE(total_proc_cpu, 105.0);
    // KDE PSS sum across all processes must not exceed physical RAM
    EXPECT_LE(static_cast<std::uint64_t>(total_proc_pss_kib) * 1024ULL, s2.mem_total_bytes);
}

SYSMON_TEST(HardwareProbesDoNotCrash) {
    const auto mobo = telemetry::ReadMotherboardSnapshot();
    const auto gpu = telemetry::ReadGpuSnapshot();
    const auto bat = telemetry::ReadBatterySnapshot(false);
    const auto audio = telemetry::ReadAudioDevices();

    EXPECT_FALSE(gpu.vendor.empty());
    EXPECT_GE(bat.percentage, 0);
    EXPECT_LE(bat.percentage, 100);
    (void)mobo;
    (void)audio;
}

int main() {
    wxInitializer wx_init;
    return sysmon::test::RunAll("SysMon Network & Telemetry Tests");
}
