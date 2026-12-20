// Written by tools/bank.py: do not edit.
#pragma once
#include "mz_params.h"
namespace mz {
struct BankValue { int id; float value; };
struct BankProgram { const char* name; int count; BankValue values[40]; };
static const BankProgram factoryBank[] = {
    {"First Light", 12, {{kmodelA, 4}, {kmodelB, 6}, {kmodelC, 19}, {kmodelD, 26}, {kpath, 1}, {kpsize, 45}, {kprate, 0.18f}, {kaatk, 60}, {karel, 900}, {krmix, 30}, {kchorus, 20}, {kvolume, -6}}},
    {"Glass Cathedral", 13, {{kmodelA, 20}, {kmodelB, 7}, {kmodelC, 21}, {kmodelD, 26}, {kpath, 8}, {kpsize, 70}, {kprate, 0.12f}, {kaatk, 300}, {karel, 2500}, {krmix, 45}, {krsize, 80}, {kdrift, 35}, {kvolume, -6.3f}}},
    {"Velvet Section", 15, {{kmodelA, 4}, {kmodelB, 5}, {kmodelC, 4}, {kmodelD, 12}, {ktuneC, -12}, {kmy, 70}, {kpath, 5}, {kpsize, 40}, {kprate, 0.15f}, {kaatk, 120}, {karel, 700}, {kchorus, 35}, {krmix, 28}, {kbright, -10}, {kvolume, -11.2f}}},
    {"Choir Circle", 12, {{kmodelA, 6}, {kmodelB, 8}, {kmodelC, 7}, {kmodelD, 27}, {kpath, 1}, {kpsize, 85}, {kprate, 0.1f}, {kaatk, 150}, {karel, 900}, {krmix, 35}, {kdrift, 40}, {kvolume, -12.5f}}},
    {"Hollow Tide", 12, {{kmodelA, 25}, {kmodelB, 26}, {kmodelC, 2}, {kmodelD, 30}, {kpath, 2}, {kpsize, 90}, {kprate, 0.08f}, {kaatk, 400}, {karel, 2000}, {krmix, 40}, {kchorus, 30}, {kvolume, -6}}},
    {"Metal Sky", 13, {{kmodelA, 28}, {kmodelB, 22}, {kmodelC, 26}, {kmodelD, 31}, {kpath, 8}, {kpsize, 70}, {kprate, 0.1f}, {kstretch, 20}, {kaatk, 600}, {karel, 3500}, {krmix, 50}, {krsize, 85}, {kvolume, -2.6f}}},
    {"Slow Aurora", 14, {{kmodelA, 26}, {kmodelB, 7}, {kmodelC, 4}, {kmodelD, 20}, {kpath, 7}, {kpsize, 100}, {kprate, 0.05f}, {ktime, 3}, {kaatk, 1500}, {karel, 5000}, {krmix, 55}, {krsize, 78}, {kdrift, 50}, {kvolume, -6.6f}}},
    {"Warm Blanket", 15, {{kmodelA, 0}, {kmodelB, 4}, {kmodelC, 5}, {kmodelD, 7}, {kbright, -25}, {kcutoff, 62}, {kfkey, 60}, {kaatk, 250}, {karel, 1400}, {kchorus, 45}, {kpath, 8}, {kpsize, 35}, {kprate, 0.14f}, {krmix, 30}, {kvolume, -9.5f}}},
    {"Fifth Season", 12, {{kmodelA, 30}, {kmodelB, 26}, {kmodelC, 15}, {kmodelD, 28}, {ktuneB, 7}, {kpath, 1}, {kpsize, 70}, {kprate, 0.07f}, {kaatk, 350}, {karel, 2200}, {krmix, 45}, {kvolume, -4.5f}}},
    {"Air Organ", 12, {{kmodelA, 31}, {kmodelB, 16}, {kmodelC, 9}, {kmodelD, 30}, {kpath, 6}, {kpsize, 70}, {kprate, 0.11f}, {knoise, 140}, {kaatk, 200}, {karel, 1500}, {krmix, 40}, {kvolume, -5.7f}}},
    {"Tine Dream", 16, {{kmodelA, 13}, {kmodelB, 24}, {kmodelC, 3}, {kmodelD, 7}, {kmx, 12}, {kmy, 88}, {kpath, 0}, {kpsize, 0}, {kvelbright, 60}, {kchorus, 40}, {kchrate, 0.9f}, {krmix, 18}, {karel, 450}, {kwheel, 1}, {kwheelamt, 80}, {kvolume, -4.7f}}},
    {"Hammer And Air", 14, {{kmodelA, 14}, {kmodelB, 4}, {kmodelC, 17}, {kmodelD, 9}, {kmx, 10}, {kmy, 90}, {kpath, 0}, {kpsize, 0}, {kmdec, 3000}, {kenvx, 35}, {kvelbright, 50}, {krmix, 25}, {karel, 600}, {kvolume, -4.7f}}},
    {"Nylon Halo", 14, {{kmodelA, 18}, {kmodelB, 20}, {kmodelC, 17}, {kmodelD, 7}, {kmx, 8}, {kmy, 92}, {kpath, 0}, {kpsize, 0}, {kmatk, 1200}, {kmsus, 100}, {kenvx, 70}, {karel, 1500}, {krmix, 35}, {kvolume, -7}}},
    {"Crystal Keys", 13, {{kmodelA, 20}, {kmodelB, 13}, {kmodelC, 21}, {kmodelD, 24}, {kpath, 1}, {kptrig, 1}, {kprate, 1.5f}, {kpsize, 45}, {kdmix, 25}, {kdtime, 3}, {krmix, 30}, {karel, 900}, {kvolume, -5.1f}}},
    {"Pipe Loft", 14, {{kmodelA, 16}, {kmodelB, 15}, {kmodelC, 30}, {kmodelD, 29}, {kmx, 35}, {kmy, 80}, {kpath, 0}, {kpsize, 0}, {krmix, 45}, {krsize, 75}, {kspread, 40}, {karel, 300}, {kchorus, 10}, {kvolume, -10.4f}}},
    {"Drawbar Spin", 14, {{kmodelA, 15}, {kmodelB, 30}, {kmodelC, 1}, {kmodelD, 11}, {kpath, 1}, {kpsync, 4}, {kpsize, 50}, {kchorus, 60}, {kchrate, 5.5f}, {kchdepth, 30}, {kdrive, 25}, {krmix, 12}, {karel, 120}, {kvolume, -6.9f}}},
    {"Bell Bloom", 14, {{kmodelA, 19}, {kmodelB, 20}, {kmodelC, 21}, {kmodelD, 26}, {kmx, 0}, {kmy, 100}, {kpath, 0}, {kpsize, 0}, {kmatk, 1500}, {kmsus, 100}, {kenvx, 100}, {karel, 3000}, {krmix, 40}, {kvolume, -9.8f}}},
    {"Mallet Garden", 12, {{kmodelA, 23}, {kmodelB, 24}, {kmodelC, 21}, {kmodelD, 13}, {kpath, 9}, {kpsync, 7}, {kpsize, 90}, {kdmix, 25}, {kdtime, 3}, {krmix, 25}, {karel, 700}, {kvolume, -3.8f}}},
    {"Gong Ritual", 15, {{kmodelA, 22}, {kmodelB, 19}, {kmodelC, 28}, {kmodelD, 31}, {kmx, 15}, {kmy, 85}, {kpath, 4}, {kptrig, 2}, {kprate, 0.06f}, {kpsize, 60}, {ktime, 1.5f}, {karel, 6000}, {krmix, 55}, {krsize, 90}, {kvolume, -10.2f}}},
    {"Stretch Bells", 11, {{kmodelA, 21}, {kmodelB, 19}, {kmodelC, 24}, {kmodelD, 20}, {kstretch, 45}, {kpath, 2}, {kprate, 0.3f}, {kpsize, 50}, {krmix, 40}, {karel, 2500}, {kvolume, -5.6f}}},
    {"Breath Of Bells", 17, {{kmodelA, 9}, {kmodelB, 19}, {kmodelC, 31}, {kmodelD, 21}, {kmx, 85}, {kmy, 85}, {kpath, 0}, {kpsize, 0}, {kmatk, 900}, {kmdec, 4000}, {kmsus, 0}, {kenvx, -70}, {kenvy, -30}, {karel, 2500}, {krmix, 45}, {knoise, 120}, {kvolume, -4.2f}}},
    {"Vox Machine", 14, {{kmodelA, 27}, {kmodelB, 8}, {kmodelC, 0}, {kmodelD, 25}, {kpath, 3}, {kpsync, 5}, {kpsize, 100}, {kvowel, 50}, {kvowelmix, 40}, {kaatk, 20}, {karel, 400}, {krmix, 22}, {kdmix, 15}, {kvolume, -13.1f}}},
    {"Odd Voices", 14, {{kmodelA, 8}, {kmodelB, 11}, {kmodelC, 6}, {kmodelD, 10}, {koddeven, -60}, {kvowel, 70}, {kvowelmix, 30}, {kpath, 5}, {kprate, 0.2f}, {kpsize, 70}, {kaatk, 90}, {karel, 700}, {krmix, 30}, {kvolume, -4.5f}}},
    {"Flute Breath", 17, {{kmodelA, 10}, {kmodelB, 9}, {kmodelC, 16}, {kmodelD, 7}, {kmx, 15}, {kmy, 85}, {kpath, 0}, {kpsize, 0}, {ktouch, 1}, {ktouchamt, 60}, {kaatk, 40}, {karel, 350}, {krmix, 30}, {knoise, 130}, {kvibrato, 12}, {klfodelay, 500}, {kvolume, -9.6f}}},
    {"Reed Lead", 19, {{kmodelA, 11}, {kmodelB, 10}, {kmodelC, 12}, {kmodelD, 0}, {kmx, 20}, {kmy, 80}, {kpath, 0}, {kpsize, 0}, {kvoices, 1}, {kglide, 70}, {kvibrato, 25}, {klfodelay, 400}, {ktouch, 3}, {ktouchamt, 50}, {krmix, 20}, {kdmix, 18}, {karel, 200}, {kspread, 25}, {kvolume, -2.4f}}},
    {"Brass Rise", 17, {{kmodelA, 12}, {kmodelB, 0}, {kmodelC, 11}, {kmodelD, 15}, {kmx, 10}, {kmy, 90}, {kpath, 0}, {kpsize, 0}, {kcutoff, 70}, {kfenv, 40}, {kmdec, 500}, {kaatk, 30}, {karel, 350}, {kchorus, 15}, {krmix, 22}, {kvelbright, 60}, {kvolume, -9.4f}}},
    {"Deep Sub", 20, {{kmodelA, 29}, {kmodelB, 0}, {kmodelC, 1}, {kmodelD, 3}, {kmx, 20}, {kmy, 80}, {kpath, 0}, {kpsize, 0}, {kcutoff, 45}, {kfenv, 45}, {kmdec, 250}, {kpeak, 25}, {kvoices, 0}, {kglide, 40}, {krmix, 0}, {kchorus, 0}, {kspread, 0}, {kdrift, 5}, {karel, 120}, {kvolume, -3.8f}}},
    {"Acid Morph", 20, {{kmodelA, 0}, {kmodelB, 1}, {kmodelC, 2}, {kmodelD, 11}, {kcutoff, 32}, {kpeak, 70}, {kfenv, 60}, {kmdec, 180}, {kvoices, 1}, {kglide, 60}, {kpath, 5}, {kpsync, 6}, {kpsize, 60}, {kdrive, 35}, {krmix, 5}, {kdmix, 15}, {kchorus, 0}, {kspread, 10}, {karel, 100}, {kvolume, -5.9f}}},
    {"Wide Saws", 16, {{kmodelA, 0}, {kmodelB, 28}, {kmodelC, 0}, {kmodelD, 2}, {ktuneC, -12}, {kmx, 15}, {kmy, 85}, {kpath, 0}, {kpsize, 0}, {kdrift, 100}, {kspread, 100}, {kchorus, 60}, {kcutoff, 78}, {karel, 600}, {krmix, 20}, {kvolume, -6.6f}}},
    {"Step Shards", 13, {{kmodelA, 17}, {kmodelB, 19}, {kmodelC, 1}, {kmodelD, 31}, {kpath, 9}, {kpsync, 8}, {kpsize, 100}, {kaatk, 2}, {karel, 200}, {kdmix, 30}, {kdtime, 3}, {krmix, 18}, {kvolume, -6.4f}}},
    {"Pulse Engine", 14, {{kmodelA, 2}, {kmodelB, 0}, {kmodelC, 1}, {kmodelD, 25}, {kpath, 1}, {kpsync, 6}, {kpsize, 80}, {kcutoff, 55}, {kpeak, 30}, {kdmix, 20}, {krmix, 15}, {karel, 250}, {kchorus, 15}, {kvolume, -7.9f}}},
    {"Clean Slate", 14, {{kmodelA, 3}, {kmodelB, 0}, {kmodelC, 1}, {kmodelD, 29}, {kpath, 0}, {kpsize, 0}, {kmx, 0}, {kmy, 100}, {kchorus, 0}, {krmix, 0}, {kdrift, 0}, {kspread, 0}, {karel, 200}, {kvolume, -11.3f}}},
};
}
