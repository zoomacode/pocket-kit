#pragma once
#include "markets.hpp"
#include <algorithm>

namespace kit {

// One set of members and one shared time axis for both portfolio views.
// Selection uses the newest USD price, independently of the plotted horizon.
struct Basket {
    static constexpr int limit = 6;
    int ids[limit] = {};
    int size = 0, count = 0, missing = 0;
    double value = 0, dollars[maxPoints] = {};
    float returns[limit][maxPoints] = {};
    uint32_t times[maxPoints] = {};
    bool saved = false;
    bool ready() const { return size && !missing && count >= 2; }

    Basket(const Markets& m, uint32_t now) {
        double weights[limit] = {};
        int r=m.groupRange;
        for (int i=0;i<m.size;++i) {
            if (m.shares[i]<=0) continue;
            const auto& latest=m.quotes[i][m.quotes[i][1].stamp >= m.quotes[i][0].stamp];
            if (!latest.count || strcmp(latest.currency,"USD")) { ++missing; continue; }
            double amount=m.shares[i]*latest.price;
            int at=0;
            while (at<size && weights[at]>=amount) ++at;
            if (at==limit) continue;
            size=std::min(size+1,limit);
            for (int j=size-1; j>at; --j) {
                ids[j]=ids[j-1];
                weights[j]=weights[j-1];
            }
            weights[at]=amount;
            ids[at]=i;
        }
        if (missing || !size) return;
        for (int j=0;j<size;++j) {
            const auto& q=m.quotes[ids[j]][r];
            if (!q.count || !q.times[0] || strcmp(q.currency,"USD")) ++missing;
            saved |= !m.fresh(ids[j],r,now);
            value+=weights[j];
        }
        if (missing) return;

        // Compare actual matching sessions, never zip unrelated prices by array
        // offset. For the intraday view align bars by their five-minute bucket.
        uint32_t grain=r ? 86400 : 300;
        const auto& anchor=m.quotes[ids[0]][r];
        int offsets[limit] = {};
        for (int a=0; a<anchor.count; ++a) {
            const auto bucket=anchor.times[a]/grain;
            if (a+1<anchor.count && anchor.times[a+1]/grain==bucket) continue;
            bool common=true;
            for (int j=0; j<size; ++j) {
                const auto& q=m.quotes[ids[j]][r];
                int& k=offsets[j];
                while (k+1<q.count && q.times[k+1]/grain<=bucket) ++k;
                if (q.times[k]/grain!=bucket) { common=false; break; }
            }
            if (!common) continue;
            times[count]=anchor.times[a];
            for (int j=0;j<size;++j) {
                const int i=ids[j];
                float px=m.quotes[i][r].points[offsets[j]];
                dollars[count]+=m.shares[i]*px;
                returns[j][count]=px;
            }
            ++count;
        }
        if (m.fiveDays && count>5) {
            int cut=count-5;
            memmove(dollars,dollars+cut,5*sizeof(double));
            memmove(times,times+cut,5*sizeof(uint32_t));
            for (int j=0;j<size;++j) memmove(returns[j],returns[j]+cut,5*sizeof(float));
            count=5;
        }
        for (int j=0;j<size && count;++j) {
            float base=returns[j][0];
            for (int k=0;k<count;++k) returns[j][k]=(returns[j][k]/base-1)*100;
        }
    }
};
} // namespace kit
