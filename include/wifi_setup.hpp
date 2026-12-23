#pragma once
#include "network.hpp"
#include <algorithm>
#include <cstdint>

namespace kit {

enum class WifiCommand { None, Scan, Join, Forget, Cancel };

struct WifiAP {
    char ssid[33]{};
    int rssi=0;
    bool supported=false;
};

struct WifiResult {
    enum class Code { Scanned, ScanFailed, Joined, JoinFailed, SaveFailed, Forgotten, ForgetFailed };
    Code code=Code::ScanFailed;
    static constexpr int limit=24;
    int count=0;
    WifiAP aps[limit]{};

    // Collapse repeaters into a single row and retain the strongest signals.
    void add(const char* name, int rssi, bool supported) {
        if (!name || !*name || strlen(name)>32) return;
        int i=0;
        while (i<count && strcmp(aps[i].ssid,name)) ++i;
        if (i<count) {
            if (aps[i].supported && !supported) return;
            if (aps[i].supported==supported && aps[i].rssi>=rssi) return;
            for (int j=i+1;j<count;++j) aps[j-1]=aps[j];
            --count;
        }
        i=0;
        while (i<count && aps[i].rssi>=rssi) ++i;
        if (i==limit) return;
        if (count<limit) ++count;
        for (int j=count-1;j>i;--j) aps[j]=aps[j-1];
        strcpy(aps[i].ssid,name);
        aps[i].rssi=rssi;
        aps[i].supported=supported;
    }
};

struct WifiSetup {
    enum class Mode { Info, Scanning, List, Password, Joining, ConfirmForget, Forgetting };
    enum class Keys { Lower, Upper, Digits, Symbols };
    Mode mode=Mode::Info;
    Keys keys=Keys::Lower;
    WifiCommand command=WifiCommand::None;
    WifiResult list;
    Network draft;
    int first=0;
    bool show=false;
    const char* message=nullptr;
    static constexpr int rows=4;
    static constexpr int keyTop=72, keyHeight=38;
    static constexpr int keyCount(int row) { return row==0 ? 10 : row==1 ? 9 : 7; }
    static constexpr int offset(int row) { return (320-32*keyCount(row))/2; }
    bool numbers() const { return keys==Keys::Digits || keys==Keys::Symbols; }
    bool busy() const { return mode==Mode::Scanning || mode==Mode::Joining || mode==Mode::Forgetting; }
    bool canJoin() const { return draft.ssid[0] && strlen(draft.password)>=8; }
    const char* keyRow(int row) const {
        static constexpr const char* layout[][3]={
            {"qwertyuiop","asdfghjkl","zxcvbnm"},
            {"QWERTYUIOP","ASDFGHJKL","ZXCVBNM"},
            {"1234567890","@#$%&*-_+","!?.,:/="},
            {"1234567890","()[]{}<>|","~^`'\";\\"}
        };
        return layout[int(keys)][row];
    }
    const char* shiftLabel() const {
        switch (keys) {
        case Keys::Lower: return "ABC";
        case Keys::Upper: return "abc";
        case Keys::Digits: return "#+=";
        default: return "@#?";
        }
    }
    void clearDraft() {
        draft=Network{};
        keys=Keys::Lower;
        show=false;
    }
    void leave() {
        if (busy()) command=WifiCommand::Cancel;
        clearDraft();
        mode=Mode::Info;
        message=nullptr;
        first=list.count=0;
    }
    bool back() {
        if (mode==Mode::Info) { leave(); return true; }
        if (mode==Mode::Password) {
            clearDraft();
            message=nullptr;
            mode=Mode::List;
        } else if (mode==Mode::Joining) {
            command=WifiCommand::Cancel;
            show=false;
            mode=Mode::Password;
        } else leave();
        return false;
    }
    void scan() {
        clearDraft();
        message=nullptr;
        first=list.count=0;
        command=WifiCommand::Scan;
        mode=Mode::Scanning;
    }
    void key(int x,int y) {
        if (y<38) return;
        if (y<keyTop) {
            if (x>=251) { show=!show; message=nullptr; }
            return;
        }
        int n=strlen(draft.password);
        char ch=' ';
        message=nullptr;
        if (y>=186) {
            if (x<96) { keys=numbers() ? Keys::Lower : Keys::Digits; return; }
            if (x>=216) {
                if (canJoin()) {
                    mode=Mode::Joining;
                    command=WifiCommand::Join;
                    show=false;
                }
                return;
            }
        } else {
            int row=(y-keyTop)/keyHeight;
            if (row==2 && x<48) {
                keys=Keys(int(keys)^1);
                return;
            }
            if (row==2 && x>=272) {
                if (n) draft.password[n-1]=0;
                return;
            }
            int left=offset(row);
            if (x<left || x>=320-left) return;
            ch=keyRow(row)[(x-left)/32];
        }
        if (n<63) { draft.password[n]=ch; draft.password[n+1]=0; }
    }
    void tap(int x,int y,bool configured) {
        if (busy()) return;
        if (mode==Mode::Password) { key(x,y); return; }
        if (mode==Mode::List) {
            if (y>=186) {
                if (x<100) first=std::max(0,first-rows);
                else if (x<220) scan();
                else if (first+rows<list.count) first+=rows;
            } else if (y>=40) {
                int i=first+(y-40)*rows/146;
                if (i>=list.count || !list.aps[i].supported) return;
                clearDraft();
                strcpy(draft.ssid,list.aps[i].ssid);
                mode=Mode::Password;
            }
            return;
        }
        if (y<186) return;
        if (mode==Mode::ConfirmForget) {
            if (x<160) back();
            else { mode=Mode::Forgetting; command=WifiCommand::Forget; }
        } else if (x<120 && configured) {
            message=nullptr;
            mode=Mode::ConfirmForget;
        } else scan();
    }
};
} // namespace kit
