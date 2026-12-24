#pragma once
#include <cstdint>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <filesystem>

namespace automator {
constexpr std::size_t max_events=100000;
constexpr std::int64_t max_delay=3600000000LL; // one hour in microseconds
constexpr std::int64_t max_duration=86400000000LL; // 24 hours
// Relative delay, action, first argument, second argument.
struct Event { std::int64_t us; char type; int a,b; };
using Macro=std::vector<Event>;
inline bool valid(const Event& e) {
    if(e.us<0 || e.us>max_delay) return false;
    switch(e.type) {
        case 'M': return e.a>=-100000 && e.a<=100000 && e.b>=-100000 && e.b<=100000;
        case 'D': case 'U': return e.a>=1 && e.a<=3 && e.b==0;
        case 'K': case 'R': return e.a>=1 && e.a<=254 && e.b>=0 && e.b<=1 && e.a!=119 && e.a!=120 && e.a!=121;
        case 'W': return e.a>=-12000 && e.a<=12000 && e.b==0;
        default: return false;
    }
}
inline void validate(const Macro& m) {
    if(m.size()>max_events) throw std::runtime_error("Too many events");
    std::int64_t total=0;
    for(const auto& e:m) {
        if(!valid(e)) throw std::runtime_error("Invalid event");
        total+=e.us;
        if(total>max_duration) throw std::runtime_error("Macro exceeds 24 hours");
    }
}
inline Macro read(std::istream& in) {
    std::string line;
    if(!std::getline(in,line)) throw std::runtime_error("Missing header");
    if(!line.empty() && line.back()=='\r') line.pop_back();
    if(line!="AUTOMATOR 2") throw std::runtime_error("Unsupported macro format");
    Macro m;
    while(std::getline(in,line)) {
        if(line.size()>128 || m.size()>=max_events) throw std::runtime_error("Macro is too large");
        if(line.empty() || line=="\r") continue;
        std::istringstream row(line); Event e{}; std::string extra;
        if(!(row>>e.us>>e.type>>e.a>>e.b) || (row>>extra) || !valid(e))
            throw std::runtime_error("Invalid event row");
        m.push_back(e);
    }
    if(in.bad()) throw std::runtime_error("Read failed");
    validate(m); return m;
}
inline void write(std::ostream& out,const Macro& m) {
    validate(m); out<<"AUTOMATOR 2\n";
    for(const auto& e:m) out<<e.us<<' '<<e.type<<' '<<e.a<<' '<<e.b<<'\n';
    if(!out) throw std::runtime_error("Write failed");
}
inline Macro load(const std::filesystem::path& p) {
    if(std::filesystem::file_size(p)>16*1024*1024) throw std::runtime_error("File exceeds 16 MB");
    std::ifstream in(p); if(!in) throw std::runtime_error("Cannot open macro");
    return read(in);
}
inline void save(const std::filesystem::path& p,const Macro& m) {
    std::ofstream out(p); if(!out) throw std::runtime_error("Cannot write macro");
    write(out,m); out.flush(); if(!out) throw std::runtime_error("Write failed");
}
inline std::int64_t scaled_delay(std::int64_t us,double speed) {
    if(!std::isfinite(speed)||speed<0.25||speed>4.0||us<0)
        throw std::runtime_error("Invalid playback speed or delay");
    return static_cast<std::int64_t>(std::llround(us/speed));
}
}
