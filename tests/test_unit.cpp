#include "telemetry.hpp"
#include "test_framework.hpp"
#include "theme.hpp"
#include "utils.hpp"

#include <wx/init.h>

#include <chrono>
#include <cstdint>
#include <thread>

using namespace sysmon;

SYSMON_TEST(UtilsTrim) {
    EXPECT_EQ(utils::Trim(""), std::string(""));
    EXPECT_EQ(utils::Trim("   \t\r\n  "), std::string(""));
    EXPECT_EQ(utils::Trim("  hello world \n"), std::string("hello world"));
    EXPECT_EQ(utils::Trim("sysmon"), std::string("sysmon"));
}

SYSMON_TEST(UtilsFormatBytes) {
    EXPECT_EQ(utils::FormatBytes(0).ToStdString(), std::string("0 B"));
    EXPECT_EQ(utils::FormatBytes(512).ToStdString(), std::string("512 B"));
    EXPECT_STR_CONTAINS(utils::FormatBytes(2048).ToStdString(), "KB");
    EXPECT_STR_CONTAINS(utils::FormatBytes(5ULL * 1024 * 1024).ToStdString(), "MB");
    EXPECT_STR_CONTAINS(utils::FormatBytes(3ULL * 1024 * 1024 * 1024).ToStdString(), "GB");
    EXPECT_STR_CONTAINS(utils::FormatBytes(2ULL * 1024 * 1024 * 1024 * 1024).ToStdString(), "TB");
}

SYSMON_TEST(UtilsFormatBytesFromKiBAndRate) {
    EXPECT_EQ(utils::FormatBytesFromKiB(0).ToStdString(), std::string("0 B"));
    EXPECT_EQ(utils::FormatBytesFromKiB(-10).ToStdString(), std::string("0 B"));
    EXPECT_STR_CONTAINS(utils::FormatBytesFromKiB(2048).ToStdString(), "MB");
    EXPECT_STR_CONTAINS(utils::FormatRateKB(0.0).ToStdString(), "KB/s");
    EXPECT_STR_CONTAINS(utils::FormatRateKB(2048.0).ToStdString(), "MB/s");
}

SYSMON_TEST(UtilsFormatUptime) {
    EXPECT_EQ(utils::FormatUptime(0).ToStdString(), std::string("0m"));
    EXPECT_EQ(utils::FormatUptime(300).ToStdString(), std::string("5m"));
    EXPECT_EQ(utils::FormatUptime(3660).ToStdString(), std::string("1h 1m"));
    EXPECT_EQ(utils::FormatUptime(90060).ToStdString(), std::string("1d 1h 1m"));
}

SYSMON_TEST(UtilsRunCommandAndThreadSafety) {
    wxArrayString lines;
    const long rc = utils::RunCommand("printf 'alpha\\nbeta\\n'", lines);
    EXPECT_EQ(rc, 0L);
    EXPECT_EQ(lines.size(), std::size_t{2});
    EXPECT_EQ(lines[0].ToStdString(), std::string("alpha"));
    EXPECT_EQ(lines[1].ToStdString(), std::string("beta"));

    // Verify thread-safe popen execution off main thread
    long thread_rc = -1;
    std::string thread_out;
    std::thread worker([&]() {
        wxArrayString tlines;
        thread_rc = utils::RunCommand("echo sysmon_ok", tlines);
        if (!tlines.IsEmpty()) {
            thread_out = tlines[0].ToStdString();
        }
    });
    worker.join();
    EXPECT_EQ(thread_rc, 0L);
    EXPECT_EQ(thread_out, std::string("sysmon_ok"));
}

SYSMON_TEST(TelemetryCpuAndMemory) {
    telemetry::CpuSampler sampler;
    const auto s1 = sampler.Sample();
    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    const auto s2 = sampler.Sample();

    EXPECT_GE(s2.physical_cores, 1);
    EXPECT_GE(s2.logical_threads, s2.physical_cores);
    EXPECT_GE(s2.total_usage_pct, 0.0);
    EXPECT_LE(s2.total_usage_pct, 100.0);
    EXPECT_FALSE(s2.per_core_pct.empty());
    (void)s1;

    const auto mem = telemetry::ReadMemorySnapshot();
    EXPECT_TRUE(mem.total_bytes > 0);
    EXPECT_GE(mem.used_pct, 0.0);
    EXPECT_LE(mem.used_pct, 100.0);

    // Exact non-overlapping memory partition used by the Memory donut chart
    const std::uint64_t free_part = std::min(mem.free_bytes, mem.available_bytes);
    const std::uint64_t reclaimable_cached =
        mem.available_bytes > free_part ? (mem.available_bytes - free_part) : 0ULL;
    EXPECT_EQ(mem.used_bytes + reclaimable_cached + free_part, mem.total_bytes);
    EXPECT_GE(telemetry::ReadUptimeSeconds(), 0L);
}

SYSMON_TEST(TelemetryOsSnapshot) {
    const auto os = telemetry::ReadOsSnapshot();
    EXPECT_FALSE(os.kernel_release.empty());
    EXPECT_FALSE(os.architecture.empty());
    EXPECT_FALSE(os.hostname.empty());
    EXPECT_GE(os.uptime_seconds, 0L);
}

SYSMON_TEST(BatteryThresholdColors) {
    // >= 75: Green (and Charge vs Health have distinct shades)
    const auto c_hi = theme::BatteryChargeColor(75);
    const auto h_hi = theme::BatteryHealthColor(100);
    EXPECT_TRUE(c_hi.m_green > c_hi.m_red);
    EXPECT_TRUE(h_hi.m_green > h_hi.m_red);
    EXPECT_TRUE(c_hi.m_green != h_hi.m_green);

    // 30..74: Orange
    const auto c_mid = theme::BatteryChargeColor(74);
    const auto h_mid = theme::BatteryHealthColor(30);
    EXPECT_TRUE(c_mid.m_red > 200U && c_mid.m_green > 100U && c_mid.m_blue < 50U);
    EXPECT_TRUE(h_mid.m_red > 200U && h_mid.m_green > 100U && h_mid.m_blue < 50U);

    // < 30: Red
    const auto c_low = theme::BatteryChargeColor(29);
    const auto h_low = theme::BatteryHealthColor(0);
    EXPECT_TRUE(c_low.m_red > 200U && c_low.m_green < 80U);
    EXPECT_TRUE(h_low.m_red > 200U && h_low.m_green < 80U);
}

int main() {
    wxInitializer wx_init;
    return sysmon::test::RunAll("SysMon Unit Tests");
}
