#include "node.h"

const char* nodetag_strs[] = {
    #define WRAP(TAG) #TAG,
    #define EXTRA(...) 
    #include "nodetag.def"
    #undef EXTRA
    #undef WRAP
};

