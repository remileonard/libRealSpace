//
//  WOGTreeSet.h
//  libRealSpace
//
//  Arbres de Wings of Glory : OBJECTS\TREES.IFF (FORM TREE). Chaque type d'arbre est une image (FORM TYPE / FORM SHAP)
//  et un chunk INFO (FORM TYPE / FORM TREE) dont l'entier de 32 bits de l'octet 1, ÷ 256, vaut 20 et 17,5 : pris comme
//  hauteur de l'arbre en mètres.
//
#pragma once
#include "../strike_commander/precomp.h"

class WOGTreeSet {
public:
    struct TreeType {
        float height{ 0.0f };
        RSImageSet SHAP;
    };
    std::vector<TreeType *> types;

    void InitFromRam(uint8_t *data, size_t size);

protected:
    size_t shape_count{ 0 };
    size_t info_count{ 0 };

    void parseTREE(uint8_t *data, size_t size);
    void parseTYPE(uint8_t *data, size_t size);
    void parseTYPE_TREE(uint8_t *data, size_t size);
    void parseTYPE_TREE_INFO(uint8_t *data, size_t size);
    void parseTYPE_SHAP(uint8_t *data, size_t size);
    void parseTYPE_SHAP_SHAP(uint8_t *data, size_t size);
    TreeType *typeAt(size_t index);
};
