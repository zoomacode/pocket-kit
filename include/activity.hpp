#pragma once
#include "markets.hpp"
#include <algorithm>

namespace kit {

struct Activity {
    enum class Trigger { Turn, Button, Stop, Knock };
    struct Recent {
        uint32_t session=0, lap=0, duration=0;
        char time[6]="--:--";
        char source='-';
    };
    static constexpr int limit=12;
    Recent recent[limit];
    int first=0, kept=0;
    bool available=true, running=false, error=false, pending=false;
    bool waitingKnock=false;
    uint32_t session=0, records=0, elapsed=0, split=0, last=0, laps=0, refreshed=0;
    Clock started;
    char row[128]={};

    static void stamp(const Clock& c, char (&out)[24]) {
        if (!c.valid()) { *out=0; return; }
        snprintf(out,sizeof(out),"%04d-%02d-%02dT%02d:%02d:%02d.%03u",
                 c.year,c.month,c.day,c.hour,c.minute,c.second,unsigned(c.fraction%1000));
    }
    // Only the most recent rows are needed by the display. The export reads
    // the whole journal from flash, independently of the on-screen history.
    void remember(const char* csv) {
        char copy[sizeof(row)];
        if (!csv || strlen(csv)>=sizeof(copy)) return;
        strcpy(copy,csv);
        char* fields[8]={copy};
        for (int i=1;i<8;++i) {
            char* comma=strchr(fields[i-1],',');
            if (!comma) return;
            *comma=0;
            fields[i]=comma+1;
        }
        Recent r;
        r.session=strtoul(fields[0],nullptr,10);
        r.lap=strtoul(fields[1],nullptr,10);
        r.duration=strtoul(fields[4],nullptr,10);
        if (strlen(fields[3])==23) memcpy(r.time,fields[3]+11,5);
        r.source=fields[6][0];
        if (kept<limit) ++kept;
        for (int i=kept-1;i>0;--i) recent[i]=recent[i-1];
        recent[0]=r;
    }
    bool start(const Clock& clock) {
        if (pending || error || running || !available || session==UINT32_MAX) return false;
        ++session;
        elapsed=split=last=laps=0;
        waitingKnock=false;
        started=clock;
        running=true;
        return true;
    }
    bool finish(Trigger trigger, const Clock& clock, uint32_t now, int turns) {
        if (!running || error || pending) return false;
        waitingKnock=false;
        if (trigger==Trigger::Stop) running=false;
        if (elapsed==split) return false;
        last=elapsed-split;
        split=elapsed;
        ++laps;
        char from[24],to[24];
        stamp(started,from);
        stamp(clock,to);
        started=clock;
        const char* reason=trigger==Trigger::Turn ? "turn" : trigger==Trigger::Button ? "button" :
                           trigger==Trigger::Knock ? "knock" : "stop";
        snprintf(row,sizeof(row),"%u,%u,%s,%s,%u,%u,%s,%d",unsigned(session),unsigned(laps),
                 from,to,unsigned(last),unsigned(elapsed),reason,turns*90);
        refreshed=now;
        pending=true;
        return true;
    }
    void advance(uint32_t ms, const Clock& clock, uint32_t now, int turns) {
        if (!running) return;
        elapsed+=std::min(ms,UINT32_MAX-elapsed);
        if (elapsed==UINT32_MAX) finish(Trigger::Stop,clock,now,turns);
    }
    void saved(bool success) {
        if (!pending) return;
        pending=false;
        error=!success;
        if (error) { running=false; return; }
        remember(row);
        ++records;
        *row=0;
    }
    void retry() {
        if (error) pending=true;
    }
};

} // namespace kit
