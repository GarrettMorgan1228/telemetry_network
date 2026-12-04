#include "httplib.h"
#include "json.hpp"
#include "sqlite3.h"
#include <iostream>
#include <cstdint>
#include <string>

using json = nlohmann::json;
sqlite3* db = nullptr;

namespace {
    void sendError(httplib::Response& res, int status, const std::string& message) {
        res.status = status;
        res.set_content(json{{"error", message}}.dump(), "application/json");
    }
}

int main() {
    if (sqlite3_open("telemetry.db", &db) != SQLITE_OK) {
        std::cerr << "Can't open database\n";
        return 1;
    }

    // Science data: one row per sensor reading. (boot_count, seq) is unique per device.
    sqlite3_exec(db,
        "CREATE TABLE IF NOT EXISTS readings ("
        "device_id TEXT, boot_count INTEGER, seq INTEGER, timestamp INTEGER, "
        "temp_c REAL, humidity REAL)",
        nullptr, nullptr, nullptr);

    // Housekeeping: one row per health report. Latest-wins on the station, so gaps here are expected.
    sqlite3_exec(db,
        "CREATE TABLE IF NOT EXISTS health ("
        "device_id TEXT, fw_version TEXT, timestamp INTEGER, boot_count INTEGER, "
        "reset_reason INTEGER, uptime_s INTEGER, rssi INTEGER, queue_depth INTEGER, "
        "dropped INTEGER, rejected INTEGER, sensor_failures INTEGER, "
        "free_heap INTEGER, min_free_heap INTEGER)",
        nullptr, nullptr, nullptr);

    httplib::Server server;

    // POST /readings: the station sends one sensor reading
    server.Post("/readings", [](const httplib::Request& req, httplib::Response& res) {
        std::string device;
        long long bootCount, seq, ts;
        double temp, hum;
        try { // validate before touching the database
            auto r = json::parse(req.body);
            device    = r.at("device_id").get<std::string>();
            bootCount = r.at("boot_count").get<long long>();
            seq       = r.at("seq").get<long long>();
            ts        = r.at("timestamp").get<long long>();
            temp      = r.at("temp_c").get<double>();
            hum       = r.at("humidity").get<double>();
        } catch (const std::exception& e) {
            sendError(res, 400, e.what());
            return;
        }

        sqlite3_stmt* stmt = nullptr; // ? placeholders block SQL injection
        sqlite3_prepare_v2(db,
            "INSERT INTO readings (device_id, boot_count, seq, timestamp, temp_c, humidity) "
            "VALUES (?, ?, ?, ?, ?, ?)", -1, &stmt, nullptr);
        sqlite3_bind_text(stmt, 1, device.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 2, bootCount);
        sqlite3_bind_int64(stmt, 3, seq);
        sqlite3_bind_int64(stmt, 4, ts);
        sqlite3_bind_double(stmt, 5, temp);
        sqlite3_bind_double(stmt, 6, hum);
        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        if (rc != SQLITE_DONE) {
            sendError(res, 500, "database write failed");
            return;
        }
        res.status = 201;
        res.set_content(R"({"ok":true})", "application/json");
        std::cout << "Saved " << device << " boot " << bootCount << " #" << seq << " : "
                  << temp << " C, " << hum << " %\n";
    });

    // GET /readings/<device_id>: the 100 most recent readings
    server.Get(R"(/readings/([\w-]+))", [](const httplib::Request& req, httplib::Response& res) {
        std::string device = req.matches[1].str();
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(db,
            "SELECT boot_count, seq, timestamp, temp_c, humidity FROM readings "
            "WHERE device_id = ? ORDER BY timestamp DESC LIMIT 100", -1, &stmt, nullptr);
        sqlite3_bind_text(stmt, 1, device.c_str(), -1, SQLITE_TRANSIENT);

        json rows = json::array();
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            rows.push_back(json{
                {"boot_count", sqlite3_column_int64(stmt, 0)},
                {"seq",        sqlite3_column_int64(stmt, 1)},
                {"timestamp",  sqlite3_column_int64(stmt, 2)},
                {"temp_c",     sqlite3_column_double(stmt, 3)},
                {"humidity",   sqlite3_column_double(stmt, 4)}
            });
        }
        sqlite3_finalize(stmt);
        res.set_content(rows.dump(2), "application/json");
    });

    // POST /health: the station sends one housekeeping report
    server.Post("/health", [](const httplib::Request& req, httplib::Response& res) {
        std::string device, fwVersion;
        long long ts, bootCount, resetReason, uptime, rssi, queueDepth,
                  dropped, rejected, sensorFailures, freeHeap, minFreeHeap;
        try {
            auto r = json::parse(req.body);
            device         = r.at("device_id").get<std::string>();
            fwVersion      = r.at("fw_version").get<std::string>();
            ts             = r.at("timestamp").get<long long>();
            bootCount      = r.at("boot_count").get<long long>();
            resetReason    = r.at("reset_reason").get<long long>();
            uptime         = r.at("uptime_s").get<long long>();
            rssi           = r.at("rssi").get<long long>();
            queueDepth     = r.at("queue_depth").get<long long>();
            dropped        = r.at("dropped").get<long long>();
            rejected       = r.at("rejected").get<long long>();
            sensorFailures = r.at("sensor_failures").get<long long>();
            freeHeap       = r.at("free_heap").get<long long>();
            minFreeHeap    = r.at("min_free_heap").get<long long>();
        } catch (const std::exception& e) {
            sendError(res, 400, e.what());
            return;
        }

        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(db,
            "INSERT INTO health (device_id, fw_version, timestamp, boot_count, reset_reason, "
            "uptime_s, rssi, queue_depth, dropped, rejected, sensor_failures, free_heap, min_free_heap) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)", -1, &stmt, nullptr);
        sqlite3_bind_text(stmt, 1, device.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, fwVersion.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 3, ts);
        sqlite3_bind_int64(stmt, 4, bootCount);
        sqlite3_bind_int64(stmt, 5, resetReason);
        sqlite3_bind_int64(stmt, 6, uptime);
        sqlite3_bind_int64(stmt, 7, rssi);
        sqlite3_bind_int64(stmt, 8, queueDepth);
        sqlite3_bind_int64(stmt, 9, dropped);
        sqlite3_bind_int64(stmt, 10, rejected);
        sqlite3_bind_int64(stmt, 11, sensorFailures);
        sqlite3_bind_int64(stmt, 12, freeHeap);
        sqlite3_bind_int64(stmt, 13, minFreeHeap);
        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        if (rc != SQLITE_DONE) {
            sendError(res, 500, "database write failed");
            return;
        }
        res.status = 201;
        res.set_content(R"({"ok":true})", "application/json");
        std::cout << "Health " << device << " boot " << bootCount << ": up " << uptime
                  << " s, rssi " << rssi << " dBm, queue " << queueDepth
                  << ", heap " << freeHeap << " B\n";
    });

    // GET /health/<device_id>: the 50 most recent health reports
    server.Get(R"(/health/([\w-]+))", [](const httplib::Request& req, httplib::Response& res) {
        std::string device = req.matches[1].str();
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(db,
            "SELECT fw_version, timestamp, boot_count, reset_reason, uptime_s, rssi, queue_depth, "
            "dropped, rejected, sensor_failures, free_heap, min_free_heap FROM health "
            "WHERE device_id = ? ORDER BY timestamp DESC LIMIT 50", -1, &stmt, nullptr);
        sqlite3_bind_text(stmt, 1, device.c_str(), -1, SQLITE_TRANSIENT);

        json rows = json::array();
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            rows.push_back(json{
                {"fw_version",      reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0))},
                {"timestamp",       sqlite3_column_int64(stmt, 1)},
                {"boot_count",      sqlite3_column_int64(stmt, 2)},
                {"reset_reason",    sqlite3_column_int64(stmt, 3)},
                {"uptime_s",        sqlite3_column_int64(stmt, 4)},
                {"rssi",            sqlite3_column_int64(stmt, 5)},
                {"queue_depth",     sqlite3_column_int64(stmt, 6)},
                {"dropped",         sqlite3_column_int64(stmt, 7)},
                {"rejected",        sqlite3_column_int64(stmt, 8)},
                {"sensor_failures", sqlite3_column_int64(stmt, 9)},
                {"free_heap",       sqlite3_column_int64(stmt, 10)},
                {"min_free_heap",   sqlite3_column_int64(stmt, 11)}
            });
        }
        sqlite3_finalize(stmt);
        res.set_content(rows.dump(2), "application/json");
    });

    std::cout << "Listening on port 8000...\n";
    server.listen("0.0.0.0", 8000);
    sqlite3_close(db);
}
