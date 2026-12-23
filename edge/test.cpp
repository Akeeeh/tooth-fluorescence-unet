#include "fluorescence.hpp"
#include <cassert>
#include <cstdio>
using namespace dental;

int main() {
    static_assert(Scanner<>::bytes == 9600, "mask size");
    static Scanner<> scanner;
    static uint8_t frame[320*240*2], raw[9600], clean[9600];
    Counts n;
    Rules t;
    for (int hi=0; hi<2; ++hi) {
        memset(frame,0,sizeof frame);
        auto pink = [&](int x,int y) {
            int i = 2*(320*y+x);
            frame[i+!hi] = 0xd8;
            frame[i+hi] = 0x94;
        };
        for (int y=237;y<240;y++) for(int x=317;x<320;x++) pink(x,y);
        pink(3,2); pink(2,2);
        frame[2*(320*2+4)] = frame[2*(320*2+4)+1] = 255;
        assert(scanner.scan(frame,sizeof frame,hi,3,2,320,240,t,n,raw,clean));
        assert(n.valid==317*238-1 && n.raw==10 && n.clean==5);
        assert(raw[80]==8 && clean[80]==0 && raw[9599]==224 && clean[9599]==64);
        assert(scanner.scan(frame,sizeof frame,hi,317,237,320,240,t,n));
        assert(n.valid==9 && n.raw==9 && n.clean==5);
        assert(!scanner.scan(frame,1,hi,0,0,320,240,t,n));
        assert(!scanner.scan(frame,sizeof frame,hi,0,0,321,240,t,n));
    }
    printf("PASS: RGB565 both orders, ROI, glare, isolated noise, borders, counts, masks. Scanner=%u bytes\n",
           unsigned(sizeof scanner));
}
