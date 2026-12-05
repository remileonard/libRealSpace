//
//  WOGGameFlowParser.h
//  libRealSpace
//
//  GAMEFLOW.IFF de Wings of Glory : la structure de Strike Commander, avec les scripts EFCT et les conditions REQU de
//  Gameflow_RunScript_A9C9 et Gameflow_TestRequ_A911 (IMPL_WOG_DEROULEMENT.md).
//
#pragma once
#include "../strike_commander/precomp.h"

class WOGGameFlowParser : public RSGameFlow {
protected:
    void parseOpCode(uint8_t *data, size_t size, std::vector<EFCT *> *efct_list) override;
    void parseRequBytes(uint8_t *data, size_t size, std::vector<REQU *> *requ_list) override;
};
