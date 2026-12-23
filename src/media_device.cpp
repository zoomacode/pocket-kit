#include "media_device.hpp"
#include "video_device.hpp"
#include "memo_audio.hpp"
#include <M5Unified.h>
#include <SD.h>
#include <SPI.h>
#include <esp_crc.h>
#include <mbedtls/sha256.h>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace media_device {
namespace {
using kit::Media;
using kit::Page;
using Command=Media::Command;
constexpr int maxImage=96*1024;
constexpr int maxItems=Media::maxPhotos;
constexpr uint32_t maxAudio=memo_audio::rate*Media::maxSeconds*2;
constexpr char base[]="/sd/PocketKit";
constexpr char pictures[]="/sd/PocketKit/Photos";
constexpr char voices[]="/sd/PocketKit/Memos";
constexpr char zoom[]="/sd/PocketKit/Zoom";
using Catalog=std::vector<unsigned>;
Catalog images, clips;
M5Canvas photo;
int decoded=-1;
bool decodedFill=false, listing=false;
unsigned listed=0, fillId=0;
char fillKey[65]={};
uint8_t* incoming=nullptr;
uint32_t received=0, expected=0, checksum=0, lastByte=0;
int16_t* playback=nullptr;
uint32_t playStart=0;
bool exporting=false;
unsigned sending=0;
FILE* outbound=nullptr;
uint32_t remaining=0;

struct Wav {
    char riff[4]={'R','I','F','F'};
    uint32_t size=36;
    char type[8]={'W','A','V','E','f','m','t',' '};
    uint32_t fmtSize=16;
    uint16_t pcm=1, channels=1;
    uint32_t rate=memo_audio::rate, bytesPerSec=memo_audio::rate*2;
    uint16_t align=2,bits=16;
    char data[4]={'d','a','t','a'};
    uint32_t bytes=0;
    explicit Wav(uint32_t length=0):size(length+36),bytes(length) {}
};
static_assert(sizeof(Wav)==44);

void name(char (&path)[64],bool image,unsigned id,const char* suffix=nullptr) {
    snprintf(path,sizeof(path),"%s/%c%07u.%s",image ? pictures : voices,
             image ? 'P':'M',id,suffix ? suffix : image ? "JPG" : "WAV");
}

void indexFiles(bool image,Catalog& into) {
    into.clear();
    DIR* folder=opendir(image ? pictures : voices);
    if (!folder) return;
    while (auto* entry=readdir(folder)) {
        const char* n=entry->d_name;
        if (strlen(n)!=12 || n[0]!=(image?'P':'M') ||
            strspn(n+1,"0123456789")!=7 || strcasecmp(n+8,image?".JPG":".WAV")) continue;
        unsigned id=strtoul(n+1,nullptr,10);
        if (id && into.size()<maxItems) into.push_back(id);
    }
    closedir(folder);
    std::sort(into.begin(),into.end());
}

// Only handle Pocket Kit's own short names and uncompressed mono WAVs.
FILE* openMemo(unsigned id,Wav& header) {
    char path[64];
    name(path,false,id);
    FILE* f=fopen(path,"rb");
    if (!f) return nullptr;
    bool ok=fread(&header,1,sizeof(header),f)==sizeof(header);
    const Wav wanted(header.bytes);
    if (!ok || !header.bytes || header.bytes>maxAudio || header.bytes%2 ||
        memcmp(&wanted,&header,sizeof(header)) || fseek(f,0,SEEK_END) ||
        ftell(f)!=long(header.bytes+sizeof(header)) || fseek(f,sizeof(header),SEEK_SET)) {
        fclose(f);
        return nullptr;
    }
    return f;
}

void selectMemo(Media& m) {
    m.durationMs=m.memoId=0;
    // A retry remounts the card. The pending take still lives in PSRAM.
    if (!m.unsaved) m.positionMs=0;
    if (!m.memoCount) return;
    m.memoId=clips[m.memoIndex];
    Wav header;
    auto f=openMemo(m.memoId,header);
    if (f) { m.durationMs=header.bytes/(memo_audio::rate/500); fclose(f); }
    else m.message="Can't read memo";
}

void mount(Media& m) {
    decoded=-1;
    m.photo=nullptr;
    m.message=nullptr;
    if (m.sd) SD.end();
    int cs=M5.getPin(m5::pin_name_t::sd_spi_cs);
    if (cs>=0) SPI.begin(M5.getPin(m5::pin_name_t::sd_spi_sclk),M5.getPin(m5::pin_name_t::sd_spi_miso),
                         M5.getPin(m5::pin_name_t::sd_spi_mosi),cs);
    m.sd=cs>=0 && SD.begin(cs,SPI,16000000,"/sd",5,false);
    images.clear();
    clips.clear();
    if (m.sd) {
        indexFiles(true,images);
        indexFiles(false,clips);
    }
    m.photoCount=images.size();
    m.memoCount=clips.size();
    m.photoIndex=0;
    m.memoIndex=std::max(0,m.memoCount-1);
    selectMemo(m);
}

bool publish(int fd,const char* tmp,const char* path,const uint8_t* data,uint32_t bytes,bool audio) {
    const Wav header(bytes);
    bool ok=!audio || write(fd,&header,sizeof(header))==sizeof(header);
    for (uint32_t i=0;ok && i<bytes;) {
        uint32_t n=std::min(16384u,bytes-i);
        ok=write(fd,data+i,n)==ssize_t(n);
        i+=n;
    }
    ok=ok && fsync(fd)==0;
    struct stat st;
    if (close(fd)!=0 || !ok || !stat(path,&st) || rename(tmp,path)!=0) {
        unlink(tmp);
        return false;
    }
    return true;
}

// Stage writes under an exclusive temporary name. No existing file is opened
// for writing, and a full or removed card never makes a partial file visible.
bool save(bool image,const uint8_t* data,uint32_t bytes) {
    Catalog& files=image ? images : clips;
    if (!data || !bytes || files.size()>=maxItems) return false;
    mkdir(base,0755);
    mkdir(image ? pictures : voices,0755);
    unsigned id=files.empty() ? 1 : files.back()+1;
    char path[64],tmp[64];
    struct stat st;
    int fd=-1;
    for (int tries=0;tries<128 && id<=9999999;++tries,++id) {
        name(path,image,id);
        name(tmp,image,id,"TMP");
        if (!stat(path,&st)) continue;
        fd=open(tmp,O_WRONLY|O_CREAT|O_EXCL,0600);
        if (fd>=0) break;
        if (errno!=EEXIST) return false;
    }
    if (fd<0 || !publish(fd,tmp,path,data,bytes,!image)) return false;
    files.push_back(id);
    return true;
}

bool decode(const uint8_t* jpeg,uint32_t bytes) {
    if (!jpeg || bytes<4 || jpeg[0]!=0xff || jpeg[1]!=0xd8 || jpeg[bytes-2]!=0xff || jpeg[bytes-1]!=0xd9)
        return false;
    if (!photo.getBuffer()) {
        photo.setPsram(true);
        photo.setColorDepth(16);
        if (!photo.createSprite(320,240)) return false;
    }
    photo.fillScreen(0);
    return photo.drawJpg(jpeg,bytes,0,0,320,240);
}

// Keep a separate crop keyed to the actual fitted JPEG. Reusing a numbered
// slot after a card edit can never show a crop from the previous photo.
void zoomPath(char (&path)[100],const char* key,const char* suffix="JPG") {
    snprintf(path,sizeof(path),"%s/%s.%s",zoom,key,suffix);
}

bool saveFill() {
    char path[100],tmp[100];
    mkdir(zoom,0755);
    zoomPath(path,fillKey);
    zoomPath(tmp,fillKey,"TMP");
    int fd=open(tmp,O_WRONLY|O_CREAT|O_EXCL,0600);
    return fd>=0 && publish(fd,tmp,path,incoming,received,false);
}

struct Jpeg {
    uint8_t* data=nullptr;
    size_t bytes=0;
    ~Jpeg() { free(data); }
    bool read(const char* path) {
        struct stat st;
        if (stat(path,&st)!=0 || st.st_size<=0 || st.st_size>maxImage) return false;
        auto f=fopen(path,"rb");
        if (!f) return false;
        bytes=st.st_size;
        data=static_cast<uint8_t*>(ps_malloc(bytes));
        bool ok=data && fread(data,1,bytes,f)==bytes;
        fclose(f);
        return ok;
    }
    bool original(unsigned id,char (&key)[65]) {
        char path[64];
        name(path,true,id);
        unsigned char digest[32];
        if (!read(path) || mbedtls_sha256_ret(data,bytes,digest,0)!=0) return false;
        constexpr char hex[]="0123456789abcdef";
        for (int i=0;i<32;++i) {
            key[i*2]=hex[digest[i]>>4];
            key[i*2+1]=hex[digest[i]&15];
        }
        key[64]=0;
        return true;
    }
};

bool loadPhoto(Media& m) {
    char key[65],path[100];
    Jpeg fit;
    if (!fit.original(images[m.photoIndex],key)) return false;
    if (m.frame.fill) {
        zoomPath(path,key);
        Jpeg crop;
        if (crop.read(path) && decode(crop.data,crop.bytes)) return true;
    }
    return decode(fit.data,fit.bytes);
}

void listPhoto() {
    if (listed==images.size()) {
        Serial.printf("PHOTOS/1 END %u\n",listed);
        listing=false;
        return;
    }
    unsigned id=images[listed++];
    char key[65],path[100];
    Jpeg fit;
    if (!fit.original(id,key)) {
        listing=false;
        Serial.println("PHOTO/1 ERROR");
        return;
    }
    zoomPath(path,key);
    struct stat st;
    bool hasFill=!stat(path,&st) && st.st_size>0 && st.st_size<=maxImage;
    Serial.printf("P %u %s %d\n",id,key,hasFill);
}

void stopPlayback(Media& m) {
    memo_audio::stopPlayback();
    free(playback);
    playback=nullptr;
    m.playing=false;
    m.positionMs=0;
}

void play(Media& m) {
    Wav head;
    auto f=openMemo(m.memoId,head);
    if (f) {
        playback=static_cast<int16_t*>(ps_malloc(head.bytes));
        bool ready=playback && fread(playback,1,head.bytes,f)==head.bytes;
        fclose(f);
        if (ready && memo_audio::play(playback,head.bytes/2)) {
            playStart=millis();
            m.playing=true;
            return;
        }
    }
    stopPlayback(m);
    m.message="Playback failed";
}

void finish(Media& m) {
    memo_audio::stopRecording();
    m.recording=false;
    m.positionMs=m.level=0;
    uint32_t count=memo_audio::sampleCount();
    if (!count) {
        m.message="No audio captured";
        memo_audio::release();
        return;
    }
    m.unsaved=!save(false,reinterpret_cast<const uint8_t*>(memo_audio::data()),count*2);
    if (m.unsaved) { m.positionMs=count/(memo_audio::rate/1000); m.message="Save failed. Retry"; return; }
    memo_audio::release();
    m.memoCount=clips.size();
    m.memoIndex=m.memoCount-1;
    m.message="Saved to microSD";
    selectMemo(m);
}

void endUpload(const char* result) {
    free(incoming);
    incoming=nullptr;
    Serial.println(result);
}
void endExport(bool ok) {
    if (outbound) fclose(outbound);
    outbound=nullptr;
    exporting=false;
    if (ok) Serial.printf("MEMOS/1 END %u\n",sending);
    else Serial.println("MEMOS/1 ERROR");
}
} // namespace

void begin(Media& m) { mount(m); }
bool transferring() { return exporting || incoming || listing; }

bool request(kit::State& s,const char* line,bool busy) {
    bool inventory=!strcmp(line,"PHOTOS?");
    bool fill=!strncmp(line,"FILL|",5);
    bool upload=inventory || fill || !strncmp(line,"PHOTO|",6);
    if (!upload && strcmp(line,"MEMOS?")) return false;
    auto& m=s.media;
    if (busy || m.audio() || m.unsaved || transferring()) {
        Serial.println(upload ? "PHOTO/1 BUSY" : "MEMOS/1 BUSY");
        return true;
    }
    if (!m.sd) mount(m);
    if (!m.sd) {
        Serial.println(upload ? "PHOTO/1 ERROR" : "MEMOS/1 ERROR");
        return true;
    }
    if (!upload) {
        exporting=true;
        sending=remaining=0;
        Serial.printf("MEMOS/1 BEGIN %u\n",unsigned(clips.size()));
        return true;
    }
    if (inventory) {
        listing=true;
        listed=0;
        Serial.printf("PHOTOS/1 BEGIN %u\n",unsigned(images.size()));
        return true;
    }
    if (!fill && images.size()>=maxItems) { Serial.println("PHOTO/1 FULL"); return true; }
    unsigned bytes,crc;
    char extra;
    fillId=0;
    bool valid;
    if (fill) {
        char key[65];
        Jpeg original;
        valid=sscanf(line+5,"%u|%u|%u|%64[0-9a-f]%c",&bytes,&crc,&fillId,key,&extra)==4 &&
              std::binary_search(images.begin(),images.end(),fillId) &&
              original.original(fillId,fillKey) && !strcmp(key,fillKey);
    } else valid=sscanf(line+6,"%u|%u%c",&bytes,&crc,&extra)==2;
    if (!valid || bytes>maxImage || bytes<4 ||
        !(incoming=static_cast<uint8_t*>(ps_malloc(bytes)))) {
        Serial.println("PHOTO/1 ERROR");
        return true;
    }
    received=0;
    expected=bytes;
    checksum=crc;
    lastByte=millis();
    Serial.println("PHOTO/1 READY");
    return true;
}

bool consume(Media& m,uint8_t byte) {
    if (!incoming) return false;
    incoming[received++]=byte;
    lastByte=millis();
    if (received==expected) {
        bool ok=esp_crc32_le(0,incoming,received)==checksum &&
                decode(incoming,received) && (fillId ? saveFill() : save(true,incoming,received));
        decoded=-1;
        if (ok) {
            m.demo=false;
            m.photoCount=images.size();
            if (!fillId) m.photoIndex=m.photoCount-1;
            m.slideAt=millis();
            char reply[36];
            snprintf(reply,sizeof(reply),"PHOTO/1 SAVED %u",fillId ? fillId : images.back());
            endUpload(reply);
        } else endUpload("PHOTO/1 ERROR");
    } else if (received%1024==0) Serial.println("PHOTO/1 NEXT");
    return true;
}

void pump() {
    if (listing && Serial.availableForWrite()>=64) listPhoto();
    if (incoming && millis()-lastByte>5000) endUpload("PHOTO/1 ERROR");
    if (!exporting || Serial.availableForWrite()<64) return;
    if (sending>=clips.size() && !outbound) { endExport(true); return; }
    if (!outbound) {
        Wav header;
        auto id=clips[sending++];
        outbound=openMemo(id,header);
        if (!outbound || fseek(outbound,0,SEEK_SET)) { endExport(false); return; }
        remaining=header.bytes+sizeof(header);
        Serial.printf("MEMO %u %u\n",id,unsigned(remaining));
    }
    uint8_t buf[384];
    size_t size=std::min(sizeof(buf),size_t(remaining));
    if (fread(buf,1,size,outbound)!=size || Serial.write(buf,size)!=size) {
        endExport(false);
        return;
    }
    remaining-=size;
    if (!remaining) { fclose(outbound); outbound=nullptr; }
}

bool update(kit::State& s) {
    auto& m=s.media;
    auto command=m.command;
    m.command=Command::None;
    bool changed=command!=Command::None;
    const bool memo=s.page==Page::Memo && !s.focus.alert;
    memo_audio::pump();
    if (m.recording && (!memo || !memo_audio::recording() || command==Command::Save)) {
        finish(m);
        return true;
    }
    if (m.playing && (!memo || !memo_audio::playing() || changed)) {
        stopPlayback(m);
        changed=true;
    }
    // chooseMemo() already advanced the index. Reading its header on a
    // separate handle leaves the USB export position and file list intact.
    if (changed && command!=Command::Select && (transferring() || video_device::transferring())) {
        m.message="USB transfer active";
        return true;
    }
    if (command!=Command::None) m.message=nullptr;
    if (command==Command::Mount) mount(m);
    if (memo) {
        if (command==Command::Record && !m.unsaved && m.sd) {
            if (clips.size()>=maxItems) m.message="Memo folder full";
            else if (!memo_audio::beginRecording(Media::maxSeconds)) m.message="Mic unavailable";
            else m.recording=true;
        }
        if (command==Command::Save && m.unsaved) { mount(m); if (m.sd) finish(m); }
        if (command==Command::Play && m.memoId && !m.unsaved) play(m);
        if (command==Command::Select) selectMemo(m);
        if (m.recording) {
            uint32_t n=memo_audio::sampleCount();
            m.positionMs=n/(memo_audio::rate/1000);
            int peak=0;
            for (unsigned i=n>640?n-640:0;i<n;++i)
                peak=std::max(peak,std::abs(int(memo_audio::data()[i])));
            m.level=std::max(m.level*3/4,std::min(100,peak/120));
        } else if (m.playing) m.positionMs=millis()-playStart;
    }
    if (s.page!=Page::Photos && s.page!=Page::FrameSettings) m.demo=false;
    if (s.visiblePage()==Page::Photos && !m.demo && m.hasPhotos() &&
        (decoded!=m.photoIndex || decodedFill!=m.frame.fill || (!m.photo && (s.showingIdlePhotos || !m.message)))) {
        decoded=m.photoIndex;
        decodedFill=m.frame.fill;
        bool ok=loadPhoto(m);
        m.photo=ok ? photo.getBuffer() : nullptr;
        if (!s.showingIdlePhotos) m.message=ok ? nullptr : "Can't read photo";
        if (!ok) {
            s.showingIdlePhotos=false;
            m.controls=true;
            struct stat st;
            if (stat(pictures,&st)!=0 && !transferring() && !video_device::transferring()) {
                SD.end();
                m.sd=false;
                m.memoCount=m.photoCount=0;
            }
        }
        changed=true;
    }
    return changed;
}
} // namespace media_device
