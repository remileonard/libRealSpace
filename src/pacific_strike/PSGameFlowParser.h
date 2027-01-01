#pragma once
#include "../strike_commander/precomp.h"

class PSGameFlowParser : public RSGameFlow {
protected:
    void parseOpCode(uint8_t *data, size_t size, std::vector<EFCT *>* efct_list) override;
    void parseRequBytes(uint8_t* data, size_t size, std::vector<REQU *>* requ_list) override;
    void parseMISS_SCEN(uint8_t *data, size_t size) override;
    void parseMISS_SCEN_TUNE(uint8_t *data, size_t size);
public:
    PSGameFlowParser();
    ~PSGameFlowParser();
};