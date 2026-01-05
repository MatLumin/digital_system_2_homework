#include <stdlib.h>


//the micro controller commits suicide


void commit_suicide()
{
    char * c = (char *) calloc(1, sizeof(char));
    while (true)
    {
        c++;
        *c = 'L';
    }
}

