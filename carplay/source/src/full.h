#pragma once
// When the car is asked for the whole screen. It may lose such a request while it is busy (seen in the car: at times only
// the second one worked), so it is asked again until it is done. Not after Home, or nobody could leave the app.
struct FullScreen {
    enum : unsigned { Opened=8, Touched=5, First=500, Again=2000, Longest=6000, Fresh=8000 };
    unsigned left=0,at=0,asked=0,moveAt=0; bool moving=false;
    // The app has come up in its tile
    void opened(unsigned now) { left=Opened; at=now+First; asked=0; }
    // A touch is never kept waiting: the car does not always say that a move is over
    void touched(unsigned now) { left=Touched; at=now; asked=0; moving=false; }
    // A phone has come. The radio then often puts the app back into its tile by itself, which looks like Home (seen in the car)
    unsigned cameAt=0;
    void came(unsigned now) { cameAt=now|1; }
    void there() { left=0; }                              // or gone from the screen
    // The car begins to move the app, and has done so. It does not always say the second.
    void begins(unsigned now) { moving=true; moveAt=now; }
    void ends() { moving=false; }
    bool stuck(unsigned now) { if(!moving || now-moveAt<Longest) return false; moving=false; return true; }
    bool ask(unsigned now) {                              // only while the app is in its tile
        if(cameAt && now-cameAt>=Fresh && (int)(now-cameAt)>=0) cameAt=0;
        if(cameAt && !left) { cameAt=0; opened(now); }
        if(!left || moving || (int)(now-at)<0) return false;
        --left; ++asked; at=now+Again;
        return true;
    }
};
