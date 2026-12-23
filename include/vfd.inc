    // Rear electrodes, then phosphor, then the fine grid and the front glass.
    // Coordinates within a cell are in eighths of a pixel for a smooth slant.
    void vfdDigit(int cx,int cy,int number,int r,int power) {
        constexpr uint8_t masks[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
        const bool smallDigit=r<10;
        const int h=r+3, width=d.width();
        auto* pixels=static_cast<lgfx::swap565_t*>(d.getBuffer());
        // Each digit has a separate grid frame with leads going to the pins.
        int l=cx-r-5, right=cx+r+5, top=cy-2*h-5, base=cy+2*h+5;
        const Color wire=0x15332bu;
        if (!smallDigit) {
            for (int side : {l,right}) {
                d.drawLine(side+5,top,side-5,base,wire);
                d.drawFastVLine(side-5,base,5,wire);
            }
            for (int n=-1;n<=1;++n) {
                int a=cx+7*n-5;
                d.drawLine(a-3*n,base-4,a,base,0x245044u);
                d.drawFastVLine(a,base,6,0x245044u);
                d.drawFastVLine(a+1,base+3,3,wire);
            }
            d.drawFastHLine(l-5,base+1,2*r+11,wire);
            d.drawFastHLine(l+5,top,2*r+11,wire);
        }
        // A pale core, sharply falling green light and a broad, soft spill.
        // Use the brightest overlapping contribution to keep junctions even.
        static constexpr Color falloff[]={
            0xc6ffdc,0xaaffc8,0x80ffae,0x57ff99,0x32ff80,0x19fb6a,
            0x08f05b,0x00db51,0x00be46,0x00a83d,0x009035,0x007e30,
            0x006f2d,0x00632a,0x005827,0x004f24,0x004622,0x003d20,
            0x00371f,0x00311e,0x002c1c,0x00281a,0x002419,0x002018,
            0x001d16,0x001a14,0x001712,0x001410
        };
        auto bar=[&](int segment,int x,int y,bool vertical) {
            const bool on=power && (masks[number]&(1<<segment));
            int length=vertical ? h : r;
            int pad=on ? (smallDigit ? 7 : 14) : 3;
            int end=length*8-(smallDigit ? 22 : 37);
            int extent=length+pad;
            int dx=vertical ? pad : extent, dy=vertical ? extent : pad;
            for (int v=y-dy;v<=y+dy;++v) {
                int b=cy+v;
                if (b<44 || b>=d.height()-49) continue;
                int mid=cx+x-v/8;
                int left=std::max(13,mid-dx-1), last=std::min(width-14,mid+dx+1);
                for (int a=left;a<=last;++a) {
                    int u=std::abs(8*(a-cx-x)+v);
                    int z=std::abs(8*(v-y));
                    int across=vertical ? u : z, along=vertical ? z : u;
                    int tip=std::max(0,along-end);
                    int distance=std::max(across,tip)+std::min(across,tip)*3/8;
                    int k=smallDigit ? (distance+1)/2 : (distance+2)/4;
                    if (k>=(on ? int(std::size(falloff)) : 6)) continue;
                    Color c=on ? falloff[k] : k==5 ? 0x14332bu : 0x06251fu;
                    if (on && power<100) c=clockMix(0x06251fu,c,power);
                    auto& p=pixels[b*width+a];
                    p.set(std::max(int(p.R8()),int(c>>16)), std::max(int(p.G8()),int(c>>8&255)),
                          std::max(int(p.B8()),int(c&255)));
                }
            }
        };
        bar(0,0,-h*2,false); bar(3,0,h*2,false); bar(6,0,0,false);
        bar(1,r,-h,true); bar(2,r,h,true);
        bar(4,-r,h,true); bar(5,-r,-h,true);
    }

    void vfdGlass(bool tall) {
        int w=d.width(), bottom=d.height()-47;
        auto* pixels=static_cast<lgfx::swap565_t*>(d.getBuffer());
        // Fine control grids are visible both over the phosphor and in the gaps.
        // The horizontal heater wires terminate in small spring contacts.
        for (int row=0;row<(tall ? 2 : 1);++row) {
            int center=tall ? 121+95*row : 131;
            int span=tall ? 40 : 45;
            for (int b=center-span;b<=center+span;++b) {
                for (int a=15;a<w-15;++a) {
                    bool grid=a%4==0 && (!tall || a<145);
                    bool wire=std::abs(b-center)==(tall ? 19 : 21);
                    if (!grid && !wire) continue;
                    auto& p=pixels[b*w+a];
                    int scale=wire ? 116 : p.G8()>110 ? 192 : 222;
                    int glint=wire ? 23 : 5;
                    p.set((p.R8()*scale>>8)+glint/2,(p.G8()*scale>>8)+glint,(p.B8()*scale>>8)+glint);
                }
            }
            for (int offset : {-1,1}) {
                int b=center+offset*(tall ? 19 : 21);
                for (int a : {12,w-18}) {
                    d.fillRect(a,b-1,6,3,0x315040u);
                    d.drawFastHLine(a+1,b-1,4,0x668973u);
                }
            }
        }
        // Reflections on the curved cover stay still as the time changes.
        uint32_t fleck=14823;
        for (int b=40;b<=bottom;++b) {
            int edge=std::min(b-40,bottom-b);
            int inset=12+std::max(0,7-edge*2);
            for (int a=inset;a<w-inset;++a) {
                auto& p=pixels[b*w+a];
                int t=a+(b-40)*3/5;
                int shine=std::max(0,19-std::abs(t-87)/2)+std::max(0,12-std::abs(t-129));
                int curve=std::abs(a-w/3)/29;
                shine+=std::max(0,28-std::abs(b-43-curve)*4);
                shine+=std::max(0,12-std::abs(t-w+6)/3);
                fleck=fleck*1664525u+1013904223u;
                if (fleck>>23==0) shine+=12+(fleck>>15&31);
                if (shine) p.set(std::min(255,p.R8()+shine*3/4),std::min(255,p.G8()+shine),
                                 std::min(255,p.B8()+shine));
            }
        }
        d.drawWedgeLine(19,44,74,41,1.1f,.35f,0x65978du);
        d.drawWedgeLine(19,45,13,56,1.0f,.25f,0x456f66u);
        d.drawWedgeLine(w-17,bottom-3,w-56,bottom-1,.9f,.25f,0x3a685cu);
    }

    void vfdClock(int x,int y,const char* date,int weekday) {
        const auto& t=s.clock;
        const bool tall=s.portrait();
        const int w=d.width(), h=d.height();
        const Color mint=0x86ffb3u, pale=0x98c5b3u;
        d.fillScreen(0x0d1619u);
        // Recessed glass window with a thin chrome upper lip.
        d.fillRoundRect(6,36,w-12,h-78,10,0x4c5e5fu);
        d.fillRoundRect(7,36,w-14,h-79,9,0x04090eu);
        d.fillRoundRect(10,39,w-20,h-85,8,0x021510u);
        d.drawFastHLine(18,39,w-36,0x37635bu);
        for (int i=0;i<12;++i)
            d.drawFastHLine(16,40+i,w-32,clockMix(0x193430,0x031c19,i*9));
        const char* days[]={"SU","MO","TU","WE","TH","FR","SA"};
        for (int i=0;i<7;++i) {
            int a=x+(i-3)*(tall ? 30 : 40);
            bool lit=i==weekday;
            text(days[i],a,59,lit ? mint : 0x3b655au,type::mono::small);
            if (lit) d.fillRect(a-8,69,17,2,0x49ff9fu);
        }
        int digit=0;
        auto pair=[&](int value,int a,int b,int radius) {
            int space=radius+radius/5+6;
            vfdDigit(a-space,b,value/10,radius,s.flicker.power(digit++));
            vfdDigit(a+space,b,value%10,radius,s.flicker.power(digit++));
        };
        if (tall) {
            pair(t.hour,x-25,y-39,16);
            pair(t.minute,x-25,y+56,16);
            text("HR",185,111,pale,type::mono::small);
            text("MIN",185,222,pale,type::mono::small);
            for (int a : {132,200}) d.drawFastHLine(161,a,49,0x235048u);
            pair(t.second,185,166,7);
        } else {
            pair(t.hour,x-91,y+11,18);
            pair(t.minute,x+29,y+11,18);
            for (int dy : {-17,17}) {
                int a=x-31-dy/8;
                dot(a,y+11+dy,8,0x044926u);
                dot(a,y+11+dy,6,0x00a74fu);
                dot(a,y+11+dy,4,mint);
            }
            pair(t.second,272,153,7);
            text("SEC",274,101,0x5ca086u,type::mono::small);
        }
        vfdGlass(tall);
        text(date,14,h-20,pale,tall ? type::mono::small : type::mono::label,middle_left);
        for (int i=0;i<60;++i) {
            int stride=tall ? 2 : 3, height=i%5 ? 5 : 11;
            d.fillRect(w-13-(60-i)*stride,h-15-height,stride-1,height,
                       i<=t.second ? mint : 0x31443eu);
        }
    }
