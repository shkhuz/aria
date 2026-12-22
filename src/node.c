#include "node.h"

const char* nodekind_strs[] = {
    #define WRAP(KIND) #KIND,
    #define EXTRA(...) 
    #include "nodekind.def"
    #undef WRAP
};

