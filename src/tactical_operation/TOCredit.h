#pragma once
#include "../strike_commander/precomp.h"

class TOCredit : public SCCredit {
protected:
    std::string creditsFile(void) override;
};
