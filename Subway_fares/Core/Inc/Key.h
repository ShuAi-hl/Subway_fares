//
// Created by hlh on 2026/12/9.
//

#ifndef SUBWAY_FARES_KEY_H
#define SUBWAY_FARES_KEY_H

extern uint8_t station;
extern uint8_t cost;

uint8_t Charge();
void Get_Substring(const char *src, char *dest, int start, int len);

#endif //SUBWAY_FARES_KEY_H