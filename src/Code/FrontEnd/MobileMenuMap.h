#pragma once

bool IsWideScreen();

extern float mapScroll;

void UpdateMapArea(bool bForceTouch);
void CalculateMapLimits(float *pTop, float *pBottom, float *pLeft, float *pRight);
bool ProcessMapTeleport(bool bClicked, float fElapsedTime);
void PlaceRedMarker(bool bClicked);
void Menu_MapInitPause();
void Menu_MapRender();
void Menu_MapUpdate(float deltaTime);
