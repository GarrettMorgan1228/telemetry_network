#include "httplib.h"
#include "json.hpp"
#include "sqlite3.h"
#include <iostream>
#include <cstdint>
#include <string>

using json = nlohmann::json;
sqlite3* db = nullptr;

int main() {
    if (sqlite3_open("telemetry.db", &db) != SQLITE_OK) {
        std::cerr << "Can't open database\n";
        return 1;
    }
    sqlite3_exec(db,
        "CREATE TABLE IF NOT EXISTS readings ("
        "device_id TEXT, seq INTEGER, timestamp INTEGER, temp_c REAL, humidity REAL)",
        nullptr, nullptr, nullptr);

    httplib::Server server;

    // POST /readings: the board sends a new reading here
    server.Post("/readings", [](const httplib::Request& req, httplib::Response& res) {
        std::string device;
        uint32_t seq;
        long long ts;
        double temp, hum;
        try {                                   // validate before touching the database
            auto r = json::parse(req.body);
            device = r.at("device_id").get<std::string>();
            seq    = r.at("seq").get<uint32_t>();
            ts     = r.at("timestamp").get<long long>();
            temp   = r.at("temp_c").get<double>();
            hum    = r.at("humidity").get<double>();
        } catch (const std::exception& e) {
            res.status = 400;
            res.set_content(json{{"error", e.what()}}.dump(), "application/json");
            return;
        }

        sqlite3_stmt* stmt = nullptr;           // ? placeholders block SQL injection
        sqlite3_prepare_v2(db, "INSERT INTO readings (device_id, seq, timestamp, temp_c, humidity) VALUES (?, ?, ?, ?, ?)",
            -1, &stmt, nullptr);
        sqlite3_bind_text(stmt, 1, device.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 2, seq);
        sqlite3_bind_int64(stmt, 3, ts);
        sqlite3_bind_double(stmt, 4, temp);
        sqlite3_bind_double(stmt, 5, hum);
        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        if (rc != SQLITE_DONE) {
            res.status = 500;
            res.set_content(R"({"error":"database write failed"})", "application/json");
            return;
        }
        res.status = 201;
        res.set_content(R"({"ok":true})", "application/json");
        std::cout << "Saved " << device << " #" << seq << " : " << temp << " C, " << hum << " %\n";
    });

    // GET /readings/<device_id>: the dashboard asks for recent readings
    server.Get(R"(/readings/([\w-]+))", [](const httplib::Request& req, httplib::Response& res) {
        std::string device = req.matches[1].str();
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(db,
            "SELECT seq, timestamp, temp_c, humidity FROM readings "
            "WHERE device_id = ? ORDER BY timestamp DESC LIMIT 100", -1, &stmt, nullptr);
        sqlite3_bind_text(stmt, 1, device.c_str(), -1, SQLITE_TRANSIENT);

        json rows = json::array();
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            rows.push_back(json{
                {"seq", sqlite3_column_int64(stmt, 0)},
                {"timestamp", sqlite3_column_int64(stmt, 1)},
                {"temp_c",    sqlite3_column_double(stmt, 2)},
                {"humidity",  sqlite3_column_double(stmt, 3)}
            });
        }
        sqlite3_finalize(stmt);
        res.set_content(rows.dump(2), "application/json");
    });

    std::cout << "Listening on port 8000...\n";
    server.listen("0.0.0.0", 8000);
    sqlite3_close(db);
}