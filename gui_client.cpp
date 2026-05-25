#include "gui_client.hpp"
#include <cstdio>
#include <cstring>
#include <string>
#include <sstream>

//listing colors, buttons etc
static const char *STYLES = 
    "* { font-family: sans-serif; color: #000000; }"
    
    //bgs: screen, table, card back, card face
    "window { background-color: #9E9E9E; }"
    ".screen-bg { background-color: #9E9E9E; }"

    "#felt { background-color: #9E9E9E; }"

    ".card-back { background-color: #1c3a7a; border-radius: 8px;"
    " min-width: 52px; min-height: 72px; border: 2px solid #0D47A1; }"

    ".card-face { background-color: #FFFFFF; border-radius: 6px;" 
    " border: 1px solid #BDBDBD; min-width: 52px; min-height: 72px;"
    " padding: 4px; font-size: 13px; font-weight: bold; color #000000; }"
    

    ;