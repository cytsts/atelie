// A linha do jogo nasce com 1 MB de pilha; no Linux são 8, e é com isso que o resto conta.
#include <pthread.h>
#define pthread_attr_setdetachstate(attr, state) (pthread_attr_setstacksize(attr, 8 << 20), pthread_attr_setdetachstate(attr, state))
#include <android_native_app_glue.c>
