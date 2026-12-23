    // Bent cathodes in local coordinates. Keep the shapes open and rounded,
    // including the curved tail of the 2 and the little crossbar on the 7.
    void nixieWire(int x, int y, int digit, bool compact, int power) {
        struct Point { int8_t x, y; };
        static constexpr Point paths[][23] = {
            {{0,-32},{7,-30},{13,-25},{17,-17},{18,-8},{18,8},{17,17},{13,25},{7,30},{0,32},{-7,30},{-13,25},{-17,17},{-18,8},{-18,-8},{-17,-17},{-13,-25},{-7,-30},{0,-32}},
            {{-13,-19},{3,-32},{3,31},{99,0},{-12,31},{17,31}},
            {{-17,-20},{-13,-27},{-7,-31},{0,-32},{8,-31},{14,-27},{17,-21},{17,-14},{14,-7},{9,-1},{-8,13},{-14,20},{-18,30},{-10,28},{9,31},{17,29}},
            {{-15,-30},{16,-30},{-3,-4},{5,-4},{12,-1},{17,5},{18,13},{16,21},{11,28},{4,31},{-4,31},{-11,28},{-16,22}},
            {{10,31},{10,-31},{-19,12},{19,12}},
            {{15,-30},{-12,-30},{-15,-5},{-8,-8},{0,-9},{8,-8},{14,-3},{17,4},{17,14},{14,22},{8,29},{1,32},{-7,31},{-13,27},{-17,22}},
            {{11,-31},{1,-26},{-8,-17},{-14,-6},{-17,6},{-17,15},{-14,23},{-8,29},{0,32},{8,30},{15,24},{18,16},{17,7},{13,0},{6,-5},{-2,-6},{-10,-3},{-16,4}},
            {{-18,-30},{17,-30},{3,-5},{-3,9},{-7,30},{99,0},{-8,1},{10,1}},
            {{0,-1},{-10,-7},{-15,-14},{-15,-21},{-12,-27},{-6,-31},{3,-32},{11,-28},{15,-21},{15,-15},{11,-8},{0,-1},{-12,6},{-17,14},{-16,22},{-10,29},{0,32},{10,29},{16,22},{17,14},{12,6},{0,-1}},
            {{-11,31},{-1,26},{8,17},{14,6},{17,-6},{17,-15},{14,-23},{8,-29},{0,-32},{-8,-30},{-15,-24},{-18,-16},{-17,-7},{-13,0},{-6,5},{2,6},{10,3},{16,-4}}
        };
        constexpr int length[]={19,6,16,13,4,15,18,8,22,18};
        // Draw the whole halo before the hot core so crossings stay bright.
        constexpr Color glow[]={0x672006,0xa33303,0xff5900,0xffac16,0xfff49c};
        constexpr float widths[]={7.2f,5.2f,3.6f,2.4f,1.25f};
        // Two recessed, unpowered cathodes show through the glowing wire.
        const int recessed[]={digit==8 ? 0 : 8, digit==4 ? 2 : 4};
        for (int pass=-2;pass<(power ? 5 : 1);++pass) {
            int numeral=pass<0 ? recessed[pass+2] : digit;
            const auto* path=paths[numeral];
            Color c=pass<0 || !power ? 0x804221u : clockMix(0x351406u,glow[pass],power);
            float width=pass<0 || !power ? .52f : widths[pass];
            auto py=[&](int v){ return y+(compact ? v*4/5 : v); };
            for (int k=1;k<length[numeral];++k) {
                auto a=path[k-1], b=path[k];
                if (a.x==99 || b.x==99) continue;
                d.drawWideLine(x+a.x,py(a.y),x+b.x,py(b.y),width,c);
            }
        }
    }

    // Blend the anode screen and reflections directly into the RGB565 sprite.
    // The mesh crosses the bright wire without punching dark holes through it.
    void nixieGlass(int x,int y,int h) {
        auto* pixels=static_cast<lgfx::swap565_t*>(d.getBuffer());
        for (int i=3;i<2*h-12;++i) {
            auto* row=pixels+(y-h+i)*d.width()+x;
            if (i>=13 && i<2*h-13) {
                int span=std::min(24,std::min(i,2*h-i)+3);
                for (int j=-span;j<=span;++j) {
                    if ((i+j)%9 && (i-j)%9) continue;
                    auto& p=row[j];
                    bool hot=p.R8()>160;
                    p.set((p.R8()*3+(hot ? 80 : 192))/4,
                          (p.G8()*3+(hot ? 28 : 110))/4,(p.B8()*3+48)/4);
                }
            }
            // The reflected window follows the radius of the glass shoulders.
            int rise=std::max(0,29-std::min(i,2*h-i));
            int edge=3+int(sqrtf(29*29-rise*rise));
            auto shine=[&](int dx,int intensity) {
                auto& p=row[dx];
                int k=256-intensity;
                p.set(255-((255-p.R8())*k>>8),255-((255-p.G8())*k>>8),
                      255-((255-p.B8())*k>>8));
            };
            int fade=std::max(0,105-i*110/(2*h));
            shine(1-edge,fade);
            // Spread the highlight across the crown, narrowing at the wall.
            int wide=5+rise/3;
            for (int j=2;j<wide+5;++j) {
                int beam=wide-std::abs(5-j);
                shine(j-edge,beam*fade/(2*wide));
            }
            int bounce=std::max(0,70-std::abs(i-h-6)*2);
            shine(edge-2,bounce);
            shine(edge-3,bounce/2);
            if (i<27) {
                shine(edge-4,95-i*3);
                shine(edge-5,55-i*2);
            }
        }
    }

    void nixieTube(int x,int y,int digit,bool compact,int power) {
        int h=compact ? 45 : 58;
        int topY=y-h, base=y+h-5;
        // Glass envelope, pinched vacuum seal and the inner amber reflection.
        d.fillSmoothRoundRect(x-4,topY-6,9,10,4,0x665343u);
        d.fillSmoothRoundRect(x-2,topY-5,5,9,2,0xc7965fu);
        d.fillSmoothRoundRect(x-33,topY,67,h*2,29,0x837267u);
        d.fillSmoothRoundRect(x-32,topY+1,65,h*2-2,28,0x302321u);
        d.fillSmoothRoundRect(x-29,topY+4,59,h*2-7,25,0x160f0du);
        d.fillSmoothRoundRect(x-27,topY+8,55,h*2-12,23,clockMix(0x190f0cu,0x351406u,power));
        for (int side : {-1,1}) {
            int a=x+side*26;
            d.drawFastVLine(a,topY+24,base-topY-24,0x9c5827u);
            d.drawFastVLine(a+1,topY+24,base-topY-24,0x6e3b1du);
            d.drawFastVLine(a+4*side,topY+31,base-topY-46,0x9a6e4fu);
        }
        for (int i=-2;i<=2;++i) d.fillRect(x+8*i-1,base-9,3,12,0xb87532u);
        // The wire supports disappear behind the heated ceramic bridge.
        for (int side : {-1,1}) {
            d.drawLine(x+side*14,topY+15,x+side*23,topY+23,0x8e552du);
            d.drawFastVLine(x+side*23,topY+23,base-topY-31,0x70381cu);
            d.drawLine(x+side*23,base-14,x+side*12,base-5,0x9b5020u);
        }
        d.fillRoundRect(x-24,base-9,49,4,2,0x8d4418u);
        d.drawFastHLine(x-17,base-9,35,clockMix(0x865333u,0xff9130u,power));
        nixieWire(x,y,digit,compact,power);
        nixieGlass(x,y,h);
        // Glints on the curved left shoulder and right wall of the glass.
        d.drawWedgeLine(x-22,topY+13,x-15,topY+8,2.1f,1.5f,0xefd8bdu);
        d.drawWedgeLine(x-15,topY+8,x-7,topY+6,1.5f,.4f,0xefd8bdu);
        d.drawWedgeLine(x-26,topY+19,x-28,topY+29,1.4f,.4f,0xe1cbb6u);
        d.drawWedgeLine(x+29,y+1,x+29,base-15,.9f,.3f,0xeac49eu);
        dot(x+18,topY+11,1,0xe3b08bu);
        // Stacked brass retaining rings over a dark ribbed socket.
        d.fillRoundRect(x-30,base,61,17,4,0x241912u);
        for (int j=-26;j<=26;j+=4) d.drawFastVLine(x+j,base+4,10,0x63402bu);
        for (int row : {base,base+11}) {
            d.fillRoundRect(x-32,row,65,6,3,0x442a1cu);
            d.drawGradientHLine(x-30,row+1,18,0x714329u,0xd9a776u);
            d.drawGradientHLine(x-12,row+1,42,0xd9a776u,0x694128u);
            d.drawFastHLine(x-23,row+2,12,0x94623au);
        }
    }

    void nixieClock(int x,int y,const char* date) {
        const auto& t=s.clock;
        const bool tall=s.portrait();
        d.fillScreen(0x0e0908u);
        int bottom=d.height()-38;
        for (int i=0;i<4;++i) {
            int pair=i<2 ? t.hour : t.minute;
            int cx=x+(i%2 ? 36 : -36)+(tall ? 0 : i<2 ? -79 : 79);
            int cy=y+(tall ? (i<2 ? -70 : 49) : -9);
            nixieTube(cx,cy,i%2 ? pair%10 : pair/10,tall,s.flicker.power(i));
        }
        if (tall) {
            text("HR",219,y-70,0xd99a58u,type::mono::small);
            text("MIN",219,y+49,0xd99a58u,type::mono::small);
        } else {
            for (int cy : {y-25,y+7}) {
                dot(x,cy,7,0x5f1b04u);
                dot(x,cy,5,0xd44004u);
                dot(x,cy,3,0xff9b15u);
                dot(x,cy,2,0xffefa0u);
            }
        }
        d.fillRect(0,bottom,d.width(),38,0x261911u);
        d.drawFastHLine(0,bottom,d.width(),0x795432u);
        for (int a : {13,d.width()-14}) {
            dot(a,bottom+19,5,0x0c0907u);
            dot(a,bottom+19,4,0x855f3du);
            d.drawLine(a-2,bottom+21,a+2,bottom+17,0x25130au);
        }
        text(date,32,bottom+19,0xffcf87u,type::mono::label,middle_left);
        snprintf(buf,sizeof(buf),"%02d",t.second);
        text(buf,d.width()-64,bottom+19,0xffaf3cu,type::mono::title,middle_right);
        text("SEC",d.width()-31,bottom+19,0xe19c55u,type::mono::small,middle_right);
    }
