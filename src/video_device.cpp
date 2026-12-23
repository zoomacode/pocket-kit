#include "video_device.hpp"
#include <M5Unified.h>
#include <esp_crc.h>
#include <dirent.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

namespace video_device {
namespace {
using namespace kit;
constexpr char base[]="/sd/PocketKit/Videos";
constexpr int capacity=256;
Movie* movies=nullptr;
bool refresh=true;
bool readHeader(const char* path,VideoHeader& h) {
    struct stat st;
    if (stat(path,&st) || !S_ISREG(st.st_mode)) return false;
    FILE* f=fopen(path,"rb");
    if (!f) return false;
    bool ok=fread(&h,sizeof(h),1,f)==1 && h.valid(st.st_size);
    fclose(f);
    return ok;
}
void scan(Video& v,bool mounted) {
    refresh=v.scan=false;
    v.count=v.first=0;
    v.folder=-1;
    if (!mounted) return;
    if (!movies) movies=static_cast<Movie*>(ps_malloc(capacity*sizeof(Movie)));
    if (!movies) return;
    v.items=movies;
    DIR* dir=opendir(base);
    if (!dir) return;
    while (v.count<capacity) {
        auto entry=readdir(dir);
        if (!entry) break;
        auto name=entry->d_name;
        if (strlen(name)!=29 || name[0]!='V' || strcmp(name+25,".PKV") ||
            strspn(name+1,"0123456789abcdefABCDEF")!=24) continue;
        char path[64];
        snprintf(path,sizeof(path),"%s/%.29s",base,name);
        if (!readHeader(path,movies[v.count])) continue;
        strcpy(movies[v.count++].file,name);
    }
    closedir(dir);
    std::sort(movies,movies+v.count,[](const Movie& a,const Movie& b) {
        int order=strcmp(a.folder,b.folder);
        return order ? order<0 : strcasecmp(a.title,b.title)<0;
    });
}

bool playable(const char* path);

struct Transfer {
    int fd=-1;
    char temp[80],dest[64];
    uint32_t left,expected,crc,activity;
    uint8_t bytes[2048];
    size_t used;
    void finish(bool ok) {
        if (ok && fsync(fd)) ok=false;
        if (close(fd)) ok=false;
        fd=-1;
        struct stat st;
        ok=ok && playable(temp) && stat(dest,&st)!=0 && rename(temp,dest)==0;
        if (!ok) unlink(temp);
        else refresh=true;
        Serial.println(ok ? "VIDEO/1 SAVED" : "VIDEO/1 ERROR");
    }
} rx;

// Keep two sequential read cursors. Jump to a frame via the tail index
// only on seek or when decoding falls behind the playback clock.
struct Decoder {
    M5Canvas picture;
    FILE *image=nullptr,*sound=nullptr;
    uint32_t* index=nullptr;
    uint8_t* jpeg=nullptr;
    int16_t* pcm=nullptr;
    static constexpr uint32_t samples=4000;
    int selected=-1,frame=-1;
    uint32_t revision=0,nextSample=0,slot=0;
    bool speaker=false;
    void silence() {
        if (speaker) M5.Speaker.end();
        speaker=false;
    }
    void release(Video& v) {
        silence();
        if (image) fclose(image);
        if (sound) fclose(sound);
        image=sound=nullptr;
        free(index); free(jpeg); free(pcm);
        index=nullptr; jpeg=nullptr; pcm=nullptr;
        picture.deleteSprite();
        v.pixels=nullptr;
        selected=frame=-1;
    }
    bool fail(Video& v,const char* message) {
        release(v);
        v.playing=false;
        v.error=message;
        return true;
    }
    bool openMovie(Video& v,const char* path) {
        const auto& m=v.items[v.selected];
        VideoHeader h;
        if (!readHeader(path,h) || memcmp(&h,&m,sizeof(h))) return false;
        image=fopen(path,"rb");
        if (!image) return false;
        long bytes=(m.frames+1)*4;
        if (fseek(image,-bytes,SEEK_END)) return false;
        long tail=ftell(image);
        index=static_cast<uint32_t*>(ps_malloc(bytes));
        if (!index || tail<0 || fread(index,bytes,1,image)!=1 ||
            index[0]!=sizeof(h) || index[m.frames]!=tail-m.frames*3200*m.audio) return false;
        for (uint32_t i=0;i<m.frames;++i)
            if (index[i+1]<=index[i] || index[i+1]-index[i]>65536) return false;
        jpeg=static_cast<uint8_t*>(ps_malloc(65536));
        picture.setPsram(true);
        picture.setColorDepth(16);
        if (!jpeg || !picture.createSprite(320,240)) return false;
        if (m.audio) {
            pcm=static_cast<int16_t*>(ps_malloc(3*samples*sizeof(int16_t)));
            sound=fopen(path,"rb");
            if (!pcm || !sound) return false;
        }
        selected=v.selected;
        frame=-1;
        return true;
    }
    bool audio(const Video& v) {
        if (!sound || !v.playing || v.drag==Video::Seek) { silence(); return true; }
        uint32_t at=v.position*16,total=v.duration()*16;
        if (!speaker || (nextSample<at && !M5.Speaker.isPlaying(0))) {
            nextSample=at;
            if (fseek(sound,index[v.items[selected].frames]+2*at,SEEK_SET)) return false;
        }
        speaker=true;
        M5.Speaker.setVolume(v.volume*255/100);
        if (nextSample>=total || M5.Speaker.isPlaying(0)>=2) return true;
        // Two slots can be active. Never overwrite either during handoff.
        int16_t* block=pcm+samples*slot;
        uint32_t count=std::min(samples,total-nextSample);
        if (fread(block,2,count,sound)!=count || !M5.Speaker.playRaw(block,count,16000,false,1,0)) return false;
        nextSample+=count;
        slot=(slot+1)%3;
        return true;
    }
    bool step(Video& v) {
        if (v.error) return false;
        bool changed=selected!=v.selected || revision!=v.revision;
        bool restart=changed;
        if (selected!=v.selected) {
            release(v);
            char path[64];
            snprintf(path,sizeof(path),"%s/%s",base,v.items[v.selected].file);
            if (!openMovie(v,path)) return fail(v,"Can't open movie");
        }
        if (changed) {
            silence();
            revision=v.revision;
        }
        uint32_t ms=v.drag==Video::Seek ? v.target : v.position;
        int i=std::min(ms/100,v.items[selected].frames-1);
        if (i!=frame) {
            if (!decode(i)) return fail(v,"Can't read frame");
            v.pixels=picture.getBuffer();
            changed=true;
        }
        if (!audio(v)) return fail(v,"Audio unavailable");
        if (restart) v.anchor=millis()-v.position;
        return changed;
    }
    bool decode(int i) {
        size_t size=index[i+1]-index[i];
        if ((frame<0 || i!=frame+1) && fseek(image,index[i],SEEK_SET)) return false;
        if (size<4 || fread(jpeg,1,size,image)!=size ||
            jpeg[0]!=0xff || jpeg[1]!=0xd8 || jpeg[size-2]!=0xff || jpeg[size-1]!=0xd9 ||
            !picture.drawJpg(jpeg,size,0,0,320,240)) return false;
        frame=i;
        return true;
    }
} decoder;

// Check the index and both ends with the actual display decoder before
// publishing a USB upload. This path never turns on the speaker.
bool playable(const char* path) {
    Movie m{};
    if (!readHeader(path,m)) return false;
    Video test;
    test.items=&m;
    test.selected=0;
    bool ok=decoder.openMovie(test,path) && decoder.decode(0) && decoder.decode(m.frames-1);
    if (ok && m.audio)
        ok=!fseek(decoder.sound,decoder.index[m.frames],SEEK_SET) &&
           fread(decoder.pcm,2,1600,decoder.sound)==1600;
    decoder.release(test);
    return ok;
}
} // namespace

bool transferring() { return rx.fd>=0; }

bool request(kit::State& s,const char* line,bool busy) {
    if (strncmp(line,"VIDEO|",6)) return false;
    if (busy || transferring() || s.page==Page::Player || s.media.audio() || s.media.unsaved || !s.media.sd) {
        Serial.println("VIDEO/1 BUSY");
        return true;
    }
    unsigned size,crc;
    char key[25],extra;
    if (sscanf(line+6,"%u|%u|%24[0-9a-f]%c",&size,&crc,key,&extra)!=3 ||
        strlen(key)!=24 || size<140 || size>0x7fffffff) {
        Serial.println("VIDEO/1 ERROR");
        return true;
    }
    mkdir("/sd/PocketKit",0755);
    mkdir(base,0755);
    snprintf(rx.dest,sizeof(rx.dest),"%s/V%s.PKV",base,key);
    struct stat st;
    if (!stat(rx.dest,&st)) {
        VideoHeader h;
        Serial.println(st.st_size==size && readHeader(rx.dest,h) ? "VIDEO/1 EXISTS" : "VIDEO/1 ERROR");
        return true;
    }
    snprintf(rx.temp,sizeof(rx.temp),"%s/%s-%08lx.tmp",base,key,(unsigned long)millis());
    if (s.video.count>=capacity || (rx.fd=open(rx.temp,O_CREAT|O_EXCL|O_WRONLY,0644))<0) {
        Serial.println("VIDEO/1 ERROR");
        return true;
    }
    rx.activity=millis();
    rx.left=size;
    rx.expected=crc;
    rx.crc=rx.used=0;
    Serial.println("VIDEO/1 READY");
    return true;
}

bool consume(uint8_t byte) {
    if (!transferring()) return false;
    rx.bytes[rx.used++]=byte;
    if (--rx.left && rx.used<sizeof(rx.bytes)) return true;
    rx.activity=millis();
    rx.crc=esp_crc32_le(rx.crc,rx.bytes,rx.used);
    bool ok=write(rx.fd,rx.bytes,rx.used)==ssize_t(rx.used);
    rx.used=0;
    if (!rx.left || !ok) rx.finish(ok && rx.crc==rx.expected);
    else Serial.println("VIDEO/1 NEXT");
    return true;
}

bool update(kit::State& s) {
    if (transferring() && millis()-rx.activity>6000) rx.finish(false);
    auto& v=s.video;
    if (s.page==Page::Player && !s.focus.alert && v.selected>=0) {
        if (transferring()) { s.back(); return true; }
        return decoder.step(v);
    }
    if (decoder.selected>=0) decoder.release(v);
    if ((refresh || v.scan) && !transferring()) {
        scan(v,s.media.sd);
        return true;
    }
    return false;
}
} // namespace video_device
