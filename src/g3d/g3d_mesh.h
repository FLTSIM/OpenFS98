#ifndef G3D_MESH_H
#define G3D_MESH_H

#include "fs98/abi.h"

typedef fs98_addr (*g3d_mesh_successor)(fs98_addr program);

uint32_t g3d_mesh_compile(fs98_addr program, fs98_addr points, g3d_mesh_successor next);

#endif
