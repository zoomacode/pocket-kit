    void activityTracker() {
        const auto& a=s.activity;
        const bool tall=s.portrait(), turn=s.imu && s.prefs.turn!=TurnMode::Off;
        const bool stopped=!a.running && (a.laps || a.elapsed);
        const bool recent=!a.error && a.laps && s.now-a.refreshed<1300u;
        const bool blocked=!a.available || a.error;
        const int w=d.width(), cx=w/2, margin=tall ? 6 : 8;
        const Color accent=blocked ? red : stopped ? sun : green;

        rail(green);
        arrow(20,20,-1,blue);
        if (!terminal) arrow(28,20,-1,0x23778c);
        text("Activity",terminal ? 34 : 45,20,green,bold,middle_left);
        int link=tall ? 150 : 210;
        plate(link,5,w-link-margin,30,6,panel,line);
        text("Watch",(link+w-margin)/2-8,20,white,label);
        arrow(w-margin-14,20,1,green);

        // The large readout always measures the current lap during a run.
        // When stopped, keep the last session total until the next start.
        auto duration=[&](unsigned ms) {
            if (ms<3600000u) snprintf(buf,sizeof(buf),"%02u:%02u.%02u",ms/60000,ms/1000%60,ms/10%100);
            else snprintf(buf,sizeof(buf),"%02u:%02u:%02u",ms/3600000,ms/60000%60,ms/1000%60);
        };
        const unsigned current=a.running ? a.elapsed-a.split : a.elapsed;
        const int caption=tall ? 65 : 56;
        if (a.error) strcpy(buf,"ERROR");
        else if (!a.available) strcpy(buf,"LOG");
        else if (a.running) snprintf(buf,sizeof(buf),"LAP %02u",unsigned(a.laps+1));
        else strcpy(buf,stopped ? "TOTAL" : "READY");
        const bool knock=s.imu && s.prefs.knock!=KnockMode::Off;
        const char* hint=a.error ? "Lap not saved" : !a.available ? "Storage unavailable" :
                         stopped ? "Start a new session" :
                         a.running && a.waitingKnock ? "Knock again" :
                         knock ? (turn ? "Turn / knock x2" : "Knock twice") :
                         a.running ? (turn ? "Turn for lap" : "Tap Lap to save") :
                         turn ? "Turn 90 deg to lap" : "Press Start";
        int badge=label.width(buf)+14;
        const auto& hintFont=badge+12+label.width(hint)<=w-2*margin ? label : small;
        int left=std::max(margin,(w-badge-12-hintFont.width(hint))/2);
        d.fillRect(left,caption-10,badge,21,accent);
        text(buf,left+badge/2,caption,ink,label);
        text(hint,left+badge+12,caption,blocked ? red : a.waitingKnock ? green : dim,hintFont,middle_left);

        duration(current);
        text(buf,cx,tall ? 111 : 95,white,giant.width(buf)<=w-12 ? giant : big);
        const int step=tall ? 7 : 9;
        for (unsigned i=0;i<30;++i)
            slash(cx-15*step+i*step,tall ? 145 : 122,step-3,6,
                  i<current%1000*30/1000 ? accent : line);

        // The previous split flashes only after a successful write.
        if (tall) {
            d.drawFastHLine(margin,165,w-2*margin,line);
            d.drawFastHLine(margin,212,w-2*margin,line);
        } else d.drawFastVLine(cx,136,43,line);
        const int mid=tall ? 0 : cx/2;
        text(stopped ? "LAPS" : "TOTAL",tall ? 14 : mid,tall ? 189 : 144,
             dim,small,tall ? middle_left : middle_center);
        if (stopped) snprintf(buf,sizeof(buf),"%u",unsigned(a.laps));
        else duration(a.elapsed);
        text(buf,tall ? w-14 : mid,tall ? 189 : 167,white,
             tall && title.width(buf)<=128 ? title : bold,tall ? middle_right : middle_center);
        if (recent) d.fillRect(tall ? margin : cx+6,tall ? 215 : 134,
                               tall ? w-2*margin : cx-14,tall ? 45 : 48,green);
        if (recent && a.laps<1000) snprintf(buf,sizeof(buf),"SAVED %02u",unsigned(a.laps));
        else strcpy(buf,recent ? "SAVED" : "LAST LAP");
        text(buf,tall ? 14 : cx+mid,tall ? 237 : 144,
             recent ? ink : dim,small,tall ? middle_left : middle_center);
        if (a.laps) duration(a.last);
        else strcpy(buf,"--:--.--");
        text(buf,tall ? w-14 : cx+mid,tall ? 237 : 167,recent ? ink : a.laps ? green : dim,
             tall && title.width(buf)<=128 ? title : bold,tall ? middle_right : middle_center);

        snprintf(buf,sizeof(buf),"Log %u",unsigned(a.records));
        action(margin,tall ? 63 : 87,a.records && small.width(buf)<=(tall ? 55 : 79) ? buf : "Log");
        action(tall ? 75 : 101,tall ? 90 : 118,a.running ? "Stop" : "Start",
               blocked ? panel : a.running ? red : green,blocked ? dim : ink);
        action(tall ? 171 : 225,tall ? 63 : 87,a.error ? "Retry" : "Lap",
               a.error ? sun : panel,a.error ? ink : a.running ? white : dim);
    }
