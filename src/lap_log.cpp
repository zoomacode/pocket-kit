#include "lap_log.hpp"
#include <Arduino.h>
#include <esp_littlefs.h>
#include <esp_partition.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string_view>

namespace lap_log {
namespace {
constexpr char path[]="/lapfs/pocket-kit-laps-v1.csv";
constexpr size_t rowSize=128;
const esp_partition_t* partition=nullptr;
enum class Storage { Unavailable, Blank, Existing, Ready };
Storage storage=Storage::Unavailable;
uint32_t records=0, highest=0;
FILE* reader=nullptr;
uint32_t snapshot=0, sent=0, offset=0;

// Only the exact default_16MB data partition is eligible for initialization.
Storage inspect() {
    if (!partition || partition->encrypted || partition->address!=0xc90000 ||
        partition->size!=0x360000) return Storage::Unavailable;
    uint32_t block[256];
    for (size_t pos=0;pos<partition->size;pos+=sizeof(block)) {
        if (esp_partition_read(partition,pos,block,sizeof(block))!=ESP_OK)
            return Storage::Unavailable;
        for (auto word:block) if (word!=UINT32_MAX) return Storage::Existing;
    }
    return Storage::Blank;
}

bool mount() {
    esp_vfs_littlefs_conf_t config{};
    config.base_path="/lapfs";
    config.partition=partition;
    // Never auto-format on a mount failure or grow an existing filesystem.
    return esp_vfs_littlefs_register(&config)==ESP_OK;
}

using Field=std::string_view;
bool number(Field field, uint32_t& value) {
    value=0;
    if (field.empty()) return false;
    for (char c:field) {
        unsigned digit=unsigned(c-'0');
        if (digit>9 || value>(UINT32_MAX-digit)/10) return false;
        value=value*10+digit;
    }
    return true;
}

bool stamp(Field value) {
    if (value.empty()) return true;
    constexpr Field pattern="####-##-##T##:##:##.###";
    if (value.size()!=pattern.size()) return false;
    for (size_t i=0;i<value.size();++i) {
        if (pattern[i]=='#' ? value[i]<'0' || value[i]>'9' : value[i]!=pattern[i]) return false;
    }
    return true;
}

bool valid(Field row, uint32_t& session) {
    Field f[8];
    for (int i=0;i<7;++i) {
        size_t comma=row.find(',');
        if (comma==Field::npos) return false;
        f[i]=row.substr(0,comma);
        row.remove_prefix(comma+1);
    }
    f[7]=row;
    uint32_t n;
    return number(f[0],session) && session && number(f[1],n) && n &&
           stamp(f[2]) && stamp(f[3]) && number(f[4],n) && number(f[5],n) &&
           (f[6]=="turn" || f[6]=="button" || f[6]=="stop" || f[6]=="knock") &&
           (f[7]=="0" || f[7]=="90" || f[7]=="180" || f[7]=="270");
}

bool readJournal(void (*onRow)(const char*)) {
    FILE* file=fopen(path,"r");
    if (!file) return errno==ENOENT;
    char row[rowSize+1];
    bool ok=true;
    while (fgets(row,sizeof(row),file)) {
        size_t len=strlen(row);
        uint32_t session;
        if (!len || row[len-1]!='\n' || !valid(Field(row,len-1),session)) {
            // Leave an unexpected or damaged journal intact for recovery.
            ok=false;
            break;
        }
        row[len-1]=0;
        if (session>highest) highest=session;
        ++records;
        if (onRow) onRow(row);
        if (!(records%256)) delay(1);
    }
    ok=ok && feof(file) && !ferror(file);
    return fclose(file)==0 && ok;
}

void closeReader() {
    if (reader) fclose(reader);
    reader=nullptr;
}

void exportError() {
    closeReader();
    snapshot=sent=0;
    Serial.print("LAPS/1 ERROR\n");
}
} // namespace

bool begin(void (*onRow)(const char*)) {
    partition=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,"spiffs");
    storage=inspect();
    if (storage==Storage::Blank) return true;
    if (storage!=Storage::Existing || !mount() || !readJournal(onRow)) {
        storage=Storage::Unavailable;
        return false;
    }
    storage=Storage::Ready;
    return true;
}

uint32_t lastSession() { return highest; }
uint32_t count() { return records; }

bool append(const char* row) {
    if (!row) return false;
    size_t len=strnlen(row,rowSize);
    uint32_t session;
    if (len>=rowSize || !valid(Field(row,len),session)) return false;
    if (storage==Storage::Blank) {
        // Defer the very first flash write until a lap is actually recorded.
        storage=Storage::Unavailable;
        if (inspect()!=Storage::Blank || esp_littlefs_format_partition(partition)!=ESP_OK ||
            !mount()) return false;
        storage=Storage::Ready;
    }
    if (storage!=Storage::Ready) return false;
    // Don't retain a stale LittleFS read handle across a copy-on-write append.
    closeReader();
    int fd=open(path,O_WRONLY|O_CREAT|O_APPEND,0600);
    if (fd<0) return false;
    char line[rowSize];
    memcpy(line,row,len);
    line[len++]='\n';
    bool ok=write(fd,line,len)==ssize_t(len) && fsync(fd)==0;
    if (close(fd)!=0 || !ok) return false;
    if (session>highest) highest=session;
    ++records;
    return true;
}

void exportUsb() {
    if (exporting()) return;
    if (storage==Storage::Unavailable) { exportError(); return; }
    snapshot=records;
    sent=offset=0;
    Serial.print("LAPS/1 BEGIN\n");
    if (!snapshot) Serial.print("LAPS/1 END 0\n");
}

bool exporting() { return sent<snapshot; }

void pump() {
    if (!exporting() || Serial.availableForWrite()<64) return;
    if (!reader) {
        reader=fopen(path,"r");
        if (!reader || (offset && fseek(reader,offset,SEEK_SET)!=0)) { exportError(); return; }
    }
    // Send a single whole frame per loop so other USB replies can interleave.
    char frame[rowSize+3]="L|";
    char* row=frame+2;
    if (!fgets(row,rowSize+1,reader)) { exportError(); return; }
    size_t len=strlen(row);
    uint32_t session;
    if (!len || row[len-1]!='\n' || !valid(Field(row,len-1),session)) { exportError(); return; }
    Serial.print(frame);
    offset+=len;
    if (++sent==snapshot) {
        closeReader();
        Serial.printf("LAPS/1 END %lu\n",(unsigned long)sent);
    }
}
} // namespace lap_log
