//
//  PSMenuKeys.h
//  libRealSpace
//
//  Touches de raccourci des boutons des menus de Pacific Strike. Dans PACIFIC.EXE, chaque bouton porte le code
//  clavier de sa touche (mot haut de l'argument de son allocation, strike_commander_re/analysis/pacific/PACIFIC_MENU.md
//  § 4). Ici une action de clavier est créée par touche, à partir de InputAction::CUSTOM_ACTION_START.
//

#pragma once
#include "../strike_commander/precomp.h"

// Action liée à la touche ; la liaison n'est créée qu'une fois, même si plusieurs menus la demandent.
InputAction psMenuKeyAction(SDL_Scancode key);
bool psMenuKeyPressed(SDL_Scancode key);
