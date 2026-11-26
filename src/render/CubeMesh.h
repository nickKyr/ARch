#pragma once
#include "Mesh.h"

/*
3D reference geometry
Debug AR correctness
*/

class CubeMesh : public Mesh {
public:
    CubeMesh();

    ~CubeMesh() override = default;

    void draw() const override;   // the cube test object
};
