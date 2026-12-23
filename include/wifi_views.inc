    // Helpers included inside Screen. SSIDs stay byte-exact in the network
    // record. The built-in fonts only contain printable ASCII.
    void ssidText(const char* name,int maxChars=32) {
        int n=0;
        for (auto p=reinterpret_cast<const unsigned char*>(name); *p; ++p) {
            if ((*p&0xc0)==0x80) continue;
            if (n==maxChars) { memcpy(buf+n-3,"...",3); break; }
            buf[n++]=*p>=32 && *p<=126 ? char(*p) : '?';
        }
        buf[n]=0;
    }
    void wifiKeyboard(const WifiSetup& w) {
        rail(blue);
        arrow(20,19,-1,blue);
        ssidText(w.draft.ssid);
        text(buf,39,19,white,fit(buf,222),middle_left);
        const int n=strlen(w.draft.password);
        snprintf(buf,sizeof(buf),"%d/63",n);
        text(buf,312,19,w.canJoin() ? green : dim,legend,middle_right);
        d.fillRect(5,42,241,26,panel);
        if (w.message) text(w.message,12,55,red,small,middle_left);
        else if (!n) text("Password (8+ characters)",12,55,dim,small,middle_left);
        else {
            // Render a bounded tail. Never copy the password into a log,
            // a screenshot fixture or the screen's general scratch buffer.
            int shown=std::min(n,26);
            int x=12;
            if (n>shown) { arrow(12,55,-1,dim); x=22; }
            if (w.show) text(w.draft.password+n-shown,x,55,white,type::mono::small,middle_left);
            else for (int i=0;i<shown;++i) dot(x+i*8+3,55,2,white);
            d.drawFastVLine(x+shown*8+1,48,14,blue);
        }
        text(w.show ? "Hide" : "Show",282,55,w.show ? sun : blue,label);
        auto key=[&](int x,int y,int width,const char* value,Color tint) {
            plate(x+1,y+1,width-2,WifiSetup::keyHeight-2,5,panel,line);
            text(value,x+width/2,y+19,tint,fit(value,width-6));
        };
        for (int row=0;row<3;++row) {
            int y=WifiSetup::keyTop+row*WifiSetup::keyHeight;
            const char* chars=w.keyRow(row);
            for (int i=0;i<WifiSetup::keyCount(row);++i) {
                char value[]={chars[i],0};
                key(WifiSetup::offset(row)+i*32,y,32,value,white);
            }
            if (row==2) {
                key(0,y,48,w.shiftLabel(),blue);
                key(272,y,48,"Del",n ? sun : dim);
            }
        }
        action(5,89,w.numbers() ? "abc" : "123");
        action(99,114,"Space");
        action(218,97,"Join",w.canJoin() ? green : panel,w.canJoin() ? dark : dim);
    }
    void wifiList(const WifiSetup& w) {
        snprintf(buf,sizeof(buf),"%d / %d",w.first/4+1,(w.list.count+3)/4);
        top("Networks",blue,buf);
        for (int i=0;i<WifiSetup::rows && w.first+i<w.list.count;++i) {
            const auto& ap=w.list.aps[w.first+i];
            const int y=58+i*36;
            if (i) d.drawFastHLine(9,y-18,302,line);
            for (int k=0;k<4;++k) {
                int h=4+4*k;
                d.fillRect(12+5*k,y+8-h,3,h,ap.rssi>=-90+12*k ? green : line);
            }
            ssidText(ap.ssid,28);
            text(buf,42,y,ap.supported ? white : dim,fit(buf,203),middle_left);
            if (ap.supported) {
                text("WPA",277,y,blue,small,middle_right);
                arrow(298,y,1,blue);
            } else text("N/A",299,y,dim,small,middle_right);
        }
        action(8,87,"Prev",panel,w.first ? white : dim);
        action(101,118,"Rescan",blue,dark);
        action(225,87,"Next",panel,w.first+4<w.list.count ? white : dim);
    }
    void networkInfo() {
        using Mode=WifiSetup::Mode;
        const auto& w=s.wifi;
        if (w.mode==Mode::Password) { wifiKeyboard(w); return; }
        if (w.mode==Mode::List) { wifiList(w); return; }
        if (w.mode==Mode::ConfirmForget) {
            top("Forget network?",red,"Wi-Fi");
            ssidText(s.networkName);
            text(buf,160,80,white,fit(buf,300));
            text("Remove the saved password",160,122,dim,label);
            text("and disconnect?",160,146,dim,label);
            action(8,149,"Cancel");
            action(163,149,"Forget",red,dark);
            return;
        }
        if (w.busy()) {
            top("Wi-Fi",blue,"2.4 GHz");
            int start=(s.now/4)%360;
            d.drawCircle(160,81,25,line);
            d.fillArc(160,81,26,23,start,start+110,blue);
            text(w.mode==Mode::Joining ? "Joining" : w.mode==Mode::Scanning ? "Scanning" :
                "Forgetting",160,132,white,bold);
            if (w.mode==Mode::Joining) ssidText(w.draft.ssid);
            else strcpy(buf,w.mode==Mode::Scanning ? "Looking for networks" : "Removing saved network");
            text(buf,160,162,dim,fit(buf,300));
            action(8,304,"Cancel");
            return;
        }
        top("Wi-Fi",blue,networkState());
        if (s.networkConfigured) {
            ssidText(s.networkName);
            text(buf,160,77,s.networkConnected ? green : white,fit(buf,300));
            d.drawFastHLine(11,105,298,line);
            text("Markets",14,129,dim,label,middle_left);
            const char* feed=s.market.usb(s.now) ? "USB" : s.market.status;
            text(feed,306,129,white,fit(feed,195),middle_right);
        } else {
            for (int r : {16,26,36}) d.fillArc(160,96,r,r-3,225,315,blue);
            dot(160,96,4,blue);
            text("Connect to Wi-Fi",160,129,white,bold);
        }
        text(w.message ? w.message : "2.4 GHz / WPA Personal",160,161,dim,small);
        action(8,109,s.networkConfigured ? "Forget" : "Back");
        action(123,189,s.networkConnected ? "Change network" : "Scan networks",blue,dark);
    }
