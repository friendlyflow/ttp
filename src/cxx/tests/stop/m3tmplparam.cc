// stops, not yet: a template's template parameter
template<typename T> struct Box { T v; };
template<template<typename> class C> struct Use { C<int> c; };
int main () { Use<Box> u; u.c.v = 0; return u.c.v; }
