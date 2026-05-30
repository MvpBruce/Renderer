#pragma once

#include "mesh.h"

#include <memory>
#include <string>

// Loads the first shape of an OBJ file into a Mesh (positions, normals, UVs).
// If the file has no normals, flat normals are generated per face.
// Returns nullptr on failure.
std::unique_ptr<Mesh> loadOBJ(const std::string& path);
