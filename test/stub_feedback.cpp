// Desktop stand-in for feedback.cpp: counts events instead of playing them.
#include "../ZabArduMaze/feedback.h"
int fbBlasts, fbHurts, fbShields, fbPickups, fbFizzles, fbStairsCount;
int fbHunterSoons, fbHunters;
void fbBlast() { fbBlasts++; }
void fbHurt() { fbHurts++; }
void fbShield() { fbShields++; }
void fbPickup() { fbPickups++; }
void fbFizzle() { fbFizzles++; }
void fbStairs() { fbStairsCount++; }
void fbHunterSoon() { fbHunterSoons++; }
void fbHunter() { fbHunters++; }
