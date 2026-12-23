    void moreTools() {
        top("More tools",blue);
        const auto& m=s.media;
        const char* names[]={"Activity","Photo Frame","Voice Memo","Videos"};
        const Color colors[]={green,blue,red,violet};
        for (int i=0;i<4;++i) {
            int y=65+49*i, x=41;
            Color c=colors[i];
            plate(8,y-22,304,45,7,panel,terminal ? line : c);
            if (i==0) {
                for (int j=0;j<2;++j) {
                    int r=19-6*j;
                    d.drawRoundRect(x-r,y-r+4,2*r+1,2*r-7,r-5,c);
                }
                d.fillRect(x-7,y+6,15,14,terminal ? ink : panel);
                for (int j=-1;j<=1;++j) slash(x-3+5*j,y+8,3,12,c);
            } else if (i==1) {
                d.drawRoundRect(x-20,y-15,41,31,4,c);
                dot(x+9,y-6,4,sun);
                d.fillTriangle(x-16,y+10,x-5,y-7,x+6,y+10,c);
                d.fillTriangle(x+1,y+10,x+9,y+1,x+16,y+10,green);
            } else if (i==2) {
                constexpr int bars[]={4,9,6,17,12,6,10,4,2};
                for (int j=0;j<9;++j)
                    d.drawWideLine(x-16+4*j,y-bars[j],x-16+4*j,y+bars[j],1.15f,c);
            } else {
                d.drawRoundRect(x-19,y-14,39,29,3,c);
                for (int j=-15;j<=15;j+=6) {
                    d.fillRect(x+j-1,y-11,3,2,c);
                    d.fillRect(x+j-1,y+10,3,2,c);
                }
                d.fillTriangle(x-4,y-7,x-4,y+7,x+7,y,c);
            }
            text(names[i],76,y,white,bold,middle_left);
            if (i==0 && s.activity.running) strcpy(buf,"Live");
            else if (i && !m.sd) strcpy(buf,"No SD");
            else snprintf(buf,sizeof(buf),"%u",i==0 ? unsigned(s.activity.records) :
                          unsigned(i==1 ? m.photoCount : i==2 ? m.memoCount : s.video.count));
            text(buf,276,y,i && !m.sd ? dim : c,fit(buf,66),middle_right);
            arrow(295,y,1,c);
        }
    }

    void mediaRetry(bool photos) {
        const auto& m=s.media;
        if (photos) frameHeader();
        else top("Voice Memo",red,"microSD");
        text(m.sd ? "Send photos over USB" : "Insert a microSD card",160,79,white,bold);
        text(m.sd ? "make photos DIR=..." : "Use a FAT32 card",160,109,blue,label);
        if (m.message && *m.message) text(m.message,160,149,sun,fit(m.message,296));
        else if (m.sd) text("SD  /PocketKit/Photos",160,149,dim,small);
        action(101,118,"Retry",blue,ink);
        if (photos) action(225,87,"Demo");
    }

    // The empty gallery can preview styles without writing to the card.
    void mountainFrame(int index) {
        constexpr Color palettes[][8]={
            {0x34346b,0xfd9275,0xffe09b,0xb46776,0x693f66,0x302953,0x121933,0xffefaf},
            {0x10488a,0x55cef3,0xf6efc3,0x769db4,0x386685,0x135064,0x092833,0xfffbdf},
            {0x0b103b,0x335991,0x61ead5,0x3e6b99,0x283f71,0x171f4d,0x090e2a,0xe1fffe}
        };
        int scene=index%3, sx=scene==1 ? 93 : scene==2 ? 214 : 187;
        const auto& c=palettes[scene];
        uint32_t seed=73+scene;
        auto noise=[&](int n){ seed=seed*1664525u+1013904223u; return int((seed>>12)%n); };
        for (int y=0;y<240;++y) {
            auto color=y<91 ? clockMix(c[0],c[1],y*100/91) :
                       y<157 ? clockMix(c[1],c[2],(y-91)*100/66) : clockMix(c[1],c[5],(y-157)*100/83);
            d.drawFastHLine(0,y,320,color);
        }
        if (scene==2) for (int i=0;i<120;++i) d.drawPixel(noise(320),noise(95),c[7]);
        int sy=scene==2 ? 76 : 96;
        for (int i=4;i>0;--i) dot(sx,sy,22+i*4,clockMix(c[1],c[7],36-7*i));
        dot(sx,sy,22,c[7]);
        for (int i=0;i<20;++i) d.drawFastHLine(noise(310),68+noise(55),12+noise(55),clockMix(c[1],c[7],38));
        // Layers share a shoreline. Each peak has a sunlit snow cap.
        for (int j=0;j<3;++j) {
            int left=-40, last=126;
            while (left<320) {
                int span=85+noise(70), peak=left+span/2;
                int topY=66+24*j+noise(25), right=128+12*j+noise(5);
                if (std::abs(peak-sx)<54) topY+=23;
                for (int a=0;a<span;++a) {
                    int b=span/2;
                    int y=a<b ? last+(topY-last)*a/b : topY+(right-topY)*(a-b)/(span-b);
                    y=std::min(156,y+noise(4));
                    d.drawFastVLine(left+a,y,157-y,c[3+j]);
                    if (!j && y<topY+12 && topY<98)
                        d.drawFastVLine(left+a,y,topY+14-y+noise(6),clockMix(c[3],c[7],a<b ? 72 : 32));
                }
                last=right;
                left+=span;
            }
        }
        for (int i=0;i<170;++i) {
            int a=noise(320), b=157+noise(83);
            d.drawFastHLine(a,b,3+noise(25),std::abs(a-sx)<20 ? c[7] : clockMix(c[1],c[5],noise(100)));
        }
        for (int side : {-1,1}) {
            auto px=[&](int a){return side<0 ? a : 319-a;};
            int length=(side<0 ? 93 : 60)+noise(24);
            d.fillTriangle(px(0),165,px(length),239,px(0),239,c[6]);
            for (int a=length-3;a>=0;a-=5) {
                int h=10+noise(20)+(length-a)/3;
                int b=169+74*a/length;
                for (int j=0;j<4;++j) {
                    int r=2+j*h/24, tip=b-h+j*h/5;
                    d.fillTriangle(px(a)-r,tip+h/3,px(a),tip,px(a)+r,tip+h/3,c[6]);
                }
            }
        }
    }

    void frameHeader() {
        rail(blue);
        arrow(20,20,-1,blue);
        text("Photo Frame",34,20,blue,fit("Photo Frame",122),middle_left);
        const auto& m=s.media;
        if (m.hasPhotos()) {
            snprintf(buf,sizeof(buf),m.demo ? "Demo %d/%d" : "%d/%d",m.photoIndex+1,m.slides());
            text(buf,235,20,dim,small,middle_right);
        }
        setupButton();
    }

    void frameSettings() {
        top("Frame settings",blue,"");
        const auto& f=s.media.frame;
        const char* names[]={"Style","Next photo","Hide bars","Order","Portrait"};
        const char* styles[]={"Clean","CRT","CRT + noise"};
        for (int row=0;row<5;++row) {
            int y=56+29*row;
            text(names[row],14,y,white,label,middle_left);
            arrow(160,y,-1,blue);
            arrow(300,y,1,blue);
            int sec=row==1 ? f.slides[f.interval] : f.delays[f.hide];
            if (row==0) strcpy(buf,styles[f.look]);
            else if (row==3) strcpy(buf,f.random ? "Random" : "In order");
            else if (row==4) strcpy(buf,f.fill ? "Fill" : "Fit");
            else if (sec>=60) snprintf(buf,sizeof(buf),"%d min",sec/60);
            else snprintf(buf,sizeof(buf),"%d sec",sec);
            text(buf,230,y,row==0 ? green : blue,fit(buf,118));
            d.drawFastHLine(10,y+14,300,line);
        }
        action(101,118,"Done",blue,ink);
    }

    // Work on the display copy only. The original JPEG and decoded image
    // stay intact, and the controls are painted after the phosphor effect.
    void crtPhoto(bool noisy) {
        using Pixel=lgfx::swap565_t;
        auto* pixels=static_cast<Pixel*>(d.getBuffer());
        uint32_t seed=0xf82645u ^ (s.now/125u);
        for (int y=0;y<240;++y) {
            Pixel* row=pixels+y*320;
            Pixel prev=row[0];
            int dy=std::abs(2*y-239);
            int scan=(y&1) ? 211 : 280;
            for (int x=0;x<320;++x) {
                Pixel p=row[x], next=row[std::min(x+1,319)];
                int dx=std::abs(2*x-319);
                // Bow the visible edges of the glass and soften the corners.
                int side=319-dx-(dy*dy>>12), top=239-dy-(dx*dx>>13);
                int gap=std::min(side,top);
                if (side<44 && top<44)
                    gap=(44*44-(44-side)*(44-side)-(44-top)*(44-top))/88;
                if (gap<=0) row[x].raw=0;
                else {
                    int light=scan-(dx*dx>>12)-(dy*dy>>11);
                    if (gap<12) light=light*(gap+4)/16;
                    int grain=0;
                    if (noisy) {
                        seed=1664525u*seed+1013904223u;
                        grain=int(seed>>28)-int((seed>>16)&15);
                    }
                    auto channel=[&](int v) {
                        return uint8_t(std::clamp((v*light>>8)+grain,0,255));
                    };
                    int r=(3*p.R8()+prev.R8())>>2, b=(3*p.B8()+next.B8())>>2;
                    row[x].set(channel(r),channel(p.G8()),channel(b));
                }
                prev=p;
            }
        }
    }

    void photoClock() {
        if (!s.prefs.cornerClock || !s.clock.valid()) return;
        snprintf(buf,sizeof(buf),"%02d:%02d",s.clock.hour,s.clock.minute);
        const auto& font=type::mono::bold;
        const int w=font.width(buf)+18, h=28, left=310-w, top=230-h;
        // Tint only the display copy so bright photos stay legible. Paint
        // the time after scanlines and grain, using a steady two-digit hour.
        auto* pixels=static_cast<lgfx::swap565_t*>(d.getBuffer());
        for (int y=0;y<h;++y) {
            int edge=std::min(y,h-1-y);
            int inset=edge==0 ? 4 : edge==1 ? 2 : edge<4 ? 1 : 0;
            for (int x=inset;x<w-inset;++x) {
                auto& c=pixels[(top+y)*320+left+x];
                c.set(c.R8()/4+4,c.G8()/4+8,c.B8()/4+10);
            }
        }
        text(buf,left+w/2,top+h/2,0xffffff,font);
    }
    void photoFrame() {
        const auto& m=s.media;
        if (!m.hasPhotos()) { mediaRetry(true); return; }
        if (m.photo) memcpy(d.getBuffer(),m.photo,320*240*sizeof(uint16_t));
        else if (m.demo) mountainFrame(m.photoIndex);
        else text(m.message && *m.message ? m.message : "Loading photo",160,115,dim,label);
        if ((m.photo || m.demo) && m.frame.look!=FramePrefs::Clean)
            crtPhoto(m.frame.look==FramePrefs::NoisyCRT);
        if (s.showingIdlePhotos) { photoClock(); return; }
        if (!m.controls) return;
        d.fillRect(0,0,320,40,ink);
        frameHeader();
        d.fillRect(0,184,320,56,ink);
        action(8,87,"Prev");
        action(101,118,m.photoError() ? "Retry" : m.slideShow ? "Pause" : "Play",blue,ink);
        action(225,87,"Next");
    }

    void voiceMemo() {
        const auto& m=s.media;
        if (!m.sd && !m.unsaved) { mediaRetry(false); return; }
        const bool rec=m.recording, play=m.playing, any=m.memoCount>0;
        Color accent=rec || m.unsaved ? red : play ? green : blue;
        if (m.unsaved) strcpy(buf,"Unsaved");
        else if (rec) strcpy(buf,"Recording");
        else if (any) snprintf(buf,sizeof(buf),"%d / %d",m.memoIndex+1,m.memoCount);
        else strcpy(buf,"Ready");
        top("Voice Memo",accent,buf);
        if (m.unsaved) text("Recording length",160,59,white,label);
        else if (rec) {
            d.fillRect(121,46,78,23,red);
            dot(137,57,5,ink);
            text("REC",169,57,ink,bold);
        } else {
            if (any) snprintf(buf,sizeof(buf),"%s  %03d",play ? "Playing" : "Memo",m.memoId);
            else strcpy(buf,"New memo");
            text(buf,160,59,accent,label);
            if (m.memoCount>1) for (int direction : {-1,1}) {
                int x=160+direction*130;
                plate(x-21,78,43,56,7);
                arrow(x,106,direction,blue);
            }
        }
        auto duration=[&](unsigned ms) {
            if (ms<3600000u) snprintf(buf,sizeof(buf),"%02u:%02u",ms/60000,ms/1000%60);
            else snprintf(buf,sizeof(buf),"%02u:%02u:%02u",ms/3600000,ms/60000%60,ms/1000%60);
        };
        duration(rec || play || m.unsaved ? m.positionMs : any ? m.durationMs : 0);
        text(buf,160,100,white,giant.width(buf)<=208 ? giant : big);
        if (rec) {
            int lit=std::clamp(m.level,0,100)*32/100;
            for (int i=0;i<32;++i)
                d.fillRect(50+i*7,131,5,12,i>=lit ? line : i>=28 ? red : i>=23 ? sun : green);
        } else if (play) {
            d.fillRect(55,133,210,5,line);
            if (m.durationMs) d.fillRect(55,133,int(210ull*std::min(m.positionMs,m.durationMs)/m.durationMs),5,green);
        }
        if (m.unsaved) text("Save failed. Retry",160,155,sun,bold);
        else if (m.message && *m.message) text(m.message,160,163,sun,fit(m.message,300));
        else if (rec) text("Tap Save to finish",160,164,dim,label);
        else if (play) {
            duration(m.durationMs);
            text(buf,160,163,dim,label);
        } else text(any ? "Saved on microSD" : "Tap Record to begin",160,152,dim,label);
        if (!rec && !m.unsaved) {
            action(8,87,play ? "Stop" : "Play",panel,any ? white : dim);
            action(225,87,"Next",panel,m.memoCount>1 ? white : dim);
        }
        action(101,118,m.unsaved ? "Retry" : rec ? "Save" : "Record",m.unsaved ? sun : rec ? green : red,ink);
    }
