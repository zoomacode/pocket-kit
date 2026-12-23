    // Included inside Screen. Each face uses the same logical dial in both orientations.
    static Color clockMix(Color a, Color b, int percent) {
        auto ch = [=](int shift) {
            return (((a>>shift)&255)*(100-percent) + ((b>>shift)&255)*percent)/100;
        };
        return ch(16)<<16 | ch(8)<<8 | ch(0);
    }

    void orbitClock(int x, int y, const char* date, bool amber) {
        const auto& t = s.clock;
        const Color sky = amber ? 0x110904 : 0x04091a;
        const Color core = amber ? 0x251505 : 0x0d1634;
        const Color rings[] = {amber ? 0xff8a32u : violet, blue, amber ? white : 0xffb151u};
        d.fillScreen(sky);
        // A fixed starfield keeps the sky still as the three satellites move.
        uint32_t seed=719;
        auto next = [&]() { seed = seed*1664525u + 1013904223u; return seed>>12; };
        for (int i=0; i<175; ++i) {
            int a=3+next()%(d.width()-6), b=3+next()%(d.height()-6);
            if (b<34 && (a<92 || a>d.width()-87)) continue;
            if ((a-x)*(a-x)+(b-y)*(b-y) < 117*117) continue;
            Color c = i%2 ? blue : white;
            if (i%12==0) {
                d.drawFastHLine(a-2,b,5,clockMix(sky,c,50));
                d.drawFastVLine(a,b-3,7,clockMix(sky,c,50));
            }
            d.drawPixel(a,b,clockMix(sky,c,i%12 ? 25+next()%55 : 100));
        }
        for (int i=0; i<60; ++i)
            hand(x,y,i*6,i%5 ? 115 : 113,116,i%5 ? .6f : 1.3f,i%5 ? line : dim);
        const float angle[] = {30.f*(t.hour%12)+t.minute*.5f, 6.f*t.minute+t.second*.1f, 6.f*t.second};
        for (int j=0; j<3; ++j) {
            int r=106-10*j;
            const auto color=rings[j];
            dot(x,y,r+4,clockMix(sky,color,15));
            dot(x,y,r+3,clockMix(sky,color,25));
            if (angle[j]>.1f) {
                // Each arc brightens toward its moving endpoint.
                int count=1+int(angle[j]/22);
                for (int k=1;k<=count;++k) {
                    float start=-90+(k-1)*angle[j]/count, end=-90+k*angle[j]/count;
                    d.fillArc(x,y,r+2,r-2,start-.1f,end,clockMix(sky,color,53+47*k/count));
                }
            }
            dot(x,y,r-4,j==2 ? core : sky);
            int a=x+lroundf(r*sinf(angle[j]*rad)), b=y-lroundf(r*cosf(angle[j]*rad));
            dot(a,b,5,sky);
            dot(a,b,4,color);
            dot(a-1,b-1,2,white);
        }
        // A sun or crescent marks the local half of the day.
        if (t.hour>=6 && t.hour<18) {
            for (int i=0;i<8;++i) hand(x,y-49,i*45,10,12,1.3f,sun);
            dot(x,y-49,6,sun);
        } else {
            dot(x-1,y-49,10,white);
            dot(x+4,y-52,9,core);
            dot(x+10,y-54,1,sun);
            dot(x+7,y-48,1,sun);
        }
        snprintf(buf,sizeof(buf),"%02d:%02d",t.hour,t.minute);
        text(buf,x,y-7,white,type::giant);
        snprintf(buf,sizeof(buf),"%02d",t.second);
        text(buf,x,y+27,rings[2],type::mono::bold);
        for (int side : {-1,1}) d.drawFastHLine(x+(side<0 ? -38 : 18),y+27,21,line);
        text(date,x,y+49,blue,type::mono::small);
        if (s.portrait()) {
            const char* keys[]={"HRS","MIN","SEC"};
            for (int j=0;j<3;++j) {
                int left=x-84+j*67;
                dot(left,296,3,rings[j]);
                text(keys[j],left+10,296,rings[j],type::mono::small,middle_left);
            }
        }
    }

    void flipDigit(int x,int y,int n,bool amber) {
        // Two separate leaves, each with a rolled edge and a recessed hinge.
        Color paper=amber ? 0xffc66b : 0xf3ebd7;
        Color print=amber ? 0x29140a : 0x191b1c;
        d.fillSmoothRoundRect(x-33,y-51,67,109,7,clockMix(ink,paper,34));
        d.fillSmoothRoundRect(x-33,y-53,67,106,7,clockMix(print,paper,88));
        d.fillSmoothRoundRect(x-33,y,67,54,7,paper);
        d.drawFastHLine(x-27,y-52,55,paper);
        constexpr int digit[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
        // Chamfer the segment ends, leaving a fine channel at each join.
        for (int j=0;j<7;++j) {
            if (!(digit[n]&(1<<j))) continue;
            if (j==0 || j==3 || j==6) {
                int yy=y+(j==0 ? -37 : j==3 ? 37 : 0);
                for (int k=-5;k<=5;++k) d.drawFastHLine(x-16+abs(k),yy+k,33-2*abs(k),print);
            } else {
                int xx=x+(n==1 ? 0 : j==1 || j==2 ? 18 : -18), yy=y+(j==1 || j==5 ? -18 : 18);
                for (int k=-5;k<=5;++k) d.drawFastVLine(xx+k,yy-16+abs(k),33-2*abs(k),print);
            }
        }
        d.fillRect(x-33,y-1,67,3,ink);
        for (int hinge : {x-31,x+30}) {
            d.fillRect(hinge-2,y-6,6,13,print);
            d.fillRect(hinge-1,y-4,3,9,clockMix(print,paper,53));
        }
    }

    void flipClock(int x,int y,const char* date,bool amber) {
        const auto& t=s.clock;
        const bool tall=s.portrait();
        d.fillScreen(ink);
        Color accent=amber ? sun : 0xff8853;
        for (int i=0;i<4;++i) {
            int pair=i<2 ? t.hour : t.minute;
            int cx=x+(i%2 ? 36 : -36)+(tall ? 0 : i<2 ? -78 : 78);
            int cy=y+(tall ? (i<2 ? -63 : 57) : -10);
            flipDigit(cx,cy,i%2 ? pair%10 : pair/10,amber);
        }
        if (tall) {
            for (int i=0;i<60;++i)
                d.fillRect(19,42+i*4,i%5 ? 5 : 11,2,i<=t.second ? accent : line);
            text("HR",215,97,dim,type::mono::label);
            text("MIN",215,217,dim,type::mono::label);
        } else {
            dot(x,y-23,4,accent);
            dot(x,y+3,4,accent);
            for (int i=0;i<60;++i)
                d.fillRect(12+i*5,184,3,i%5 ? 5 : 10,i<=t.second ? accent : line);
        }
        int row=d.height()-22;
        text(date,tall ? 14 : 18,row,white,type::mono::bold,middle_left);
        snprintf(buf,sizeof(buf),"%02d",t.second);
        text(buf,d.width()-48,row,accent,type::mono::title,middle_right);
        text("SEC",d.width()-12,row,accent,type::mono::small,middle_right);
    }

    void fieldClock(int x,int y,const char* date,bool amber) {
        const auto& t=s.clock;
        Color lume=amber ? white : 0xe1ffcf;
        Color caseEdge=amber ? 0x906131 : 0x536763;
        Color dialInk=amber ? 0x170e05 : 0x0a1a19;
        Color sweep=amber ? 0xff7038 : 0xff623d;
        d.fillScreen(ink);
        dot(x,y,115,caseEdge);
        dot(x,y,113,clockMix(dialInk,caseEdge,35));
        dot(x,y,108,ink);
        dot(x,y,105,dialInk);
        for (int i=0;i<120;++i) {
            hand(x,y,i*3,110,112,.7f,i%2 ? caseEdge : ink);
            if (i%2) continue;
            int k=i/2;
            if (k%5) hand(x,y,k*6,98,102,.8f,dim);
            else if (!k) d.fillTriangle(x-6,y-102,x+6,y-102,x,y-91,lume);
            else {
                hand(x,y,k*6,93,101,2.6f,lume);
                if (!(k%15)) dot(x+lroundf(87*sinf(k*6*rad)),y-lroundf(87*cosf(k*6*rad)),2,sun);
            }
        }
        for (int i=1;i<=12;++i) {
            float a=i*30*rad;
            int r=(i%3) ? 78 : 73;
            snprintf(buf,sizeof(buf),"%d",i);
            text(buf,x+lroundf(r*sinf(a)),y-lroundf(r*cosf(a)),lume,i%3 ? type::bold : type::title);
        }
        // Keep the calendar away from the two broad hands. Move it to the
        // upper subdial when the lower one is busy, or use a small side date.
        const float hour=(t.hour%12)*30+t.minute*.5f, minute=t.minute*6+t.second*.1f;
        auto near=[&](float angle) {
            return cosf((hour-angle)*rad)>.57f || cosf((minute-angle)*rad)>.57f;
        };
        int calendar=near(180) ? (near(0) ? 0 : -36) : 36;
        int mount=y+(calendar<0 ? 37 : -37);
        for (int side : {-1,1}) {
            int base=x+side*6;
            d.drawWideLine(base-9,mount+6,base,mount-(side==1 ? 5 : 9),1.2f,dim);
            d.drawWideLine(base+9,mount+6,base,mount-(side==1 ? 5 : 9),1.2f,dim);
        }
        int dayX=x+(calendar ? 17 : near(90) ? -43 : 43);
        if (calendar) {
            d.fillRoundRect(x-33,y+calendar-11,66,22,2,caseEdge);
            d.fillRect(x-32,y+calendar-10,64,20,ink);
            snprintf(buf,sizeof(buf),"%.3s",date);
            text(buf,x-15,y+calendar,lume,type::mono::small);
        }
        d.fillRect(dayX-14,y+calendar-10,29,20,lume);
        snprintf(buf,sizeof(buf),"%02d",t.day);
        text(buf,dayX,y+calendar,dialInk,type::mono::label);
        auto pointer=[&](float angle,int reach,int half,Color fill) {
            float a=angle*rad;
            auto px=[&](int r) {return x+lroundf(r*sinf(a));};
            auto py=[&](int r) {return y-lroundf(r*cosf(a));};
            d.drawWideLine(x,y,px(reach),py(reach),half+1.5f,ink);
            d.drawWideLine(x,y,px(reach),py(reach),half,lume);
            d.drawWideLine(px(13),py(13),px(reach-2),py(reach-2),half-1.5f,fill);
        };
        pointer(hour,41,5,green);
        pointer(minute,57,3,lume);
        hand(x,y,t.second*6,-21,96,1.4f,sweep);
        float a=t.second*6*rad;
        dot(x-lroundf(19*sinf(a)),y+lroundf(19*cosf(a)),4,sweep);
        dot(x,y,6,ink);
        dot(x,y,4,sweep);
        dot(x,y,1,lume);
        if (s.portrait()) text(date,x,296,lume,type::mono::label);
    }

#include "nixie.inc"
#include "vfd.inc"
    void artClock() {
        const Clock& t = s.clock;
        const int x=d.width()/2, y=d.height()/2;
        const bool amber=s.prefs.skin==Skin::Amber;
        constexpr int offsets[]={0,3,2,5,0,3,5,1,4,6,2,4};
        const char* days[]={"SUN","MON","TUE","WED","THU","FRI","SAT"};
        const char* months[]={"JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"};
        int year=t.year-(t.month<3);
        int day=(year+year/4-year/100+year/400+offsets[t.month-1]+t.day)%7;
        char date[16];
        snprintf(date,sizeof(date),"%s %02d %s",days[day],t.day,months[t.month-1]);
        Color accent=amber ? sun : green;
        switch (s.face) {
        case ClockFace::Orbit:
            orbitClock(x,y,date,amber);
            if (!amber) accent=blue;
            break;
        case ClockFace::Flip:
            flipClock(x,y,date,amber);
            if (!amber) accent=0xff8853u;
            break;
        case ClockFace::Field:
            fieldClock(x,y,date,amber);
            break;
        case ClockFace::Nixie:
            nixieClock(x,y,date);
            accent=0xffb74du;
            break;
        case ClockFace::VFD:
            vfdClock(x,y,date,day);
            accent=0x86ffb3u;
            break;
        default: return;
        }
        arrow(18,19,-1,accent);
        snprintf(buf,sizeof(buf),"%s",faceNames[int(s.face)]);
        for (char* p=buf;*p;++p) if (*p>='a' && *p<='z') *p+='A'-'a';
        text(buf,32,19,accent,type::mono::small,middle_left);
        for (int i=0;i<int(ClockFace::Count);++i) {
            int a=d.width()-13+(i+1-int(ClockFace::Count))*11;
            if (i==int(s.face)) d.fillRoundRect(a-4,17,9,5,2,accent);
            else dot(a,19,2,clockMix(0x080e0f,accent,30));
        }
    }
