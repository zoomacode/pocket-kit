    void videoTime(uint32_t ms) {
        unsigned sec=ms/1000;
        if (sec>=3600) snprintf(buf,sizeof(buf),"%u:%02u:%02u",sec/3600,sec/60%60,sec%60);
        else snprintf(buf,sizeof(buf),"%02u:%02u",sec/60,sec%60);
    }
    void videoHeader(const char* name) {
        d.fillRect(0,0,320,40,ink);
        snprintf(buf,sizeof(buf),"%.63s",name);
        int n=strlen(buf);
        while (n>3 && label.width(buf)>178) {
            --n;
            strcpy(buf+n-3,"...");
        }
        top(buf,violet,"");
        const char* modes[]={"Clean","CRT","CRT+"};
        plate(231,5,81,30,5,panel,line);
        text(modes[s.video.style],271,20,green,label);
    }
    void videoLibrary() {
        const auto& v=s.video;
        videoHeader(v.folder<0 ? "Videos" : v.items[v.folder].folder);
        if (!v.count) {
            text(s.media.sd ? "No videos yet" : "No microSD",160,84,white,bold);
            text(s.media.sd ? "On Mac, run" : "Insert card and rescan",160,120,dim,label);
            if (s.media.sd) text("make videos",160,148,green,label);
        }
        for (int r=0;r<Video::rows;++r) {
            int i=v.row(v.first+r);
            if (i<0) break;
            const auto& m=v.items[i];
            bool folder=v.folderRow(i);
            int y=60+36*r;
            if (folder) {
                d.fillRoundRect(13,y-8,10,5,2,sun);
                d.drawRoundRect(13,y-5,21,13,2,sun);
                snprintf(buf,sizeof(buf),"%d clips",v.groupSize(i));
            } else {
                d.fillTriangle(17,y-7,17,y+7,30,y,green);
                videoTime(m.frames*100);
            }
            text(buf,307,y,folder ? sun : dim,small,middle_right);
            snprintf(buf,sizeof(buf),"%.63s",folder ? m.folder : m.title);
            int n=strlen(buf);
            while (n>3 && label.width(buf)>176) {
                --n;
                strcpy(buf+n-3,"...");
            }
            text(buf,45,y,white,label,middle_left);
            d.drawFastHLine(10,y+17,300,line);
        }
        action(8,87,"Prev",panel,v.first ? white : dim);
        action(101,118,v.folder<0 ? "Rescan" : "Play all",violet,ink);
        action(225,87,"Next",panel,v.row(v.first+4)<0 ? dim : white);
    }
    void player() {
        const auto& v=s.video;
        if (v.selected<0) return;
        if (v.pixels) memcpy(d.getBuffer(),v.pixels,320*240*2);
#ifdef LGFX_SDL
        else mountainFrame(v.selected%3);
#endif
        if (v.style) crtPhoto(v.style==2);
        if (!v.controls(s.now)) return;
        videoHeader(v.items[v.selected].title);
        if (v.error || v.drag!=Video::None) {
            plate(50,99,220,42,6,ink,line);
            if (v.drag==Video::Volume) snprintf(buf,sizeof(buf),"Volume  %d%%",v.volume);
            else videoTime(v.target);
            text(v.error ? v.error : buf,160,120,v.error ? red : green,label);
        } else if (!v.playing) {
            dot(160,120,23,ink);
            d.fillTriangle(154,108,154,132,173,120,green);
        }
        d.fillRect(0,190,320,50,ink);
        uint32_t ms=v.drag==Video::Seek ? v.target : v.position;
        int progress=uint64_t(ms)*296/v.duration();
        d.fillRect(12,199,296,3,line);
        d.fillRect(12,199,progress,3,green);
        dot(12+progress,200,5,green);
        videoTime(ms);
        text(buf,12,222,white,small,middle_left);
        videoTime(v.duration());
        text(buf,308,222,dim,small,middle_right);
        snprintf(buf,sizeof(buf),"VOL %d",v.volume);
        text(v.items[v.selected].audio ? buf : "Silent",160,222,blue,small);
    }
