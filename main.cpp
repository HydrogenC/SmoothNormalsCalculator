#include <algorithm>
#include <fbxsdk.h>
#include <vector>
#include <print>
#include <format>

// Custom formatter for FbxVector4
template<>
struct std::formatter<FbxVector4> {
    // Parse format specifier (we don't use any specifiers, just consume them)
    constexpr auto parse(std::format_parse_context& ctx) {
        auto it = ctx.begin();
        if (it != ctx.end() && *it != '}') {
            throw std::format_error("Invalid format specifier for FbxVector4");
        }
        return it;
    }
    
    // Format the FbxVector4
    auto format(const FbxVector4& vec, std::format_context& ctx) const {
        return std::format_to(ctx.out(), "({}, {}, {})", 
                              vec.mData[0], vec.mData[1], vec.mData[2]);
    }
};

// Initialize FBX SDK
bool InitializeFBXSDK(FbxManager*& manager, FbxIOSettings*& ios) {
    manager = FbxManager::Create();
    if (!manager) {
        std::println(stderr, "Error: Unable to create FBX Manager!");
        return false;
    }
    
    ios = FbxIOSettings::Create(manager, IOSROOT);
    manager->SetIOSettings(ios);
    
    ios->SetBoolProp(IMP_FBX_MATERIAL, true);
    ios->SetBoolProp(IMP_FBX_TEXTURE, true);
    ios->SetBoolProp(IMP_FBX_LINK, true);
    ios->SetBoolProp(IMP_FBX_SHAPE, true);
    ios->SetBoolProp(IMP_FBX_GOBO, true);
    ios->SetBoolProp(IMP_FBX_ANIMATION, true);
    ios->SetBoolProp(IMP_FBX_GLOBAL_SETTINGS, true);
    
    return true;
}

// Cleanup FBX SDK
void DestroyFBXSDK(FbxManager* manager) {
    if (manager) {
        manager->Destroy();
    }
}

// Load FBX scene
FbxScene* LoadFBXScene(FbxManager* manager, const char* filename) {
    FbxImporter* importer = FbxImporter::Create(manager, "");
    
    if (!importer->Initialize(filename, -1, manager->GetIOSettings())) {
        std::println(stderr, "Error: Failed to initialize importer: {}", 
                  importer->GetStatus().GetErrorString());
        importer->Destroy();
        return nullptr;
    }
    
    FbxScene* scene = FbxScene::Create(manager, "MyScene");
    if (!importer->Import(scene)) {
        std::println(stderr, "Error: Failed to import scene: {}", 
                  importer->GetStatus().GetErrorString());
        importer->Destroy();
        scene->Destroy();
        return nullptr;
    }
    
    importer->Destroy();
    std::println("Successfully loaded: {}", filename);
    return scene;
}

// Save FBX scene
bool SaveFBXScene(FbxManager* manager, FbxScene* scene, const char* filename) {
    FbxExporter* exporter = FbxExporter::Create(manager, "");
    
    int fileFormat = manager->GetIOPluginRegistry()->GetNativeWriterFormat();
    
    if (!exporter->Initialize(filename, fileFormat, manager->GetIOSettings())) {
        std::println(stderr, "Error: Failed to initialize exporter: {}", 
                  exporter->GetStatus().GetErrorString());
        exporter->Destroy();
        return false;
    }
    
    if (!exporter->Export(scene)) {
        std::println(stderr, "Error: Failed to export scene: {}", 
                  exporter->GetStatus().GetErrorString());
        exporter->Destroy();
        return false;
    }
    
    exporter->Destroy();
    std::println("Successfully saved: {}", filename);
    return true;
}

// Compute smoothed normals for each control point
// The same control point may have different normals in different faces, here we take the average
void ComputeSmoothedNormalsForMesh(FbxMesh* mesh, std::vector<FbxVector4>& smoothedNormals) {
    int controlPointCount = mesh->GetControlPointsCount();
    smoothedNormals.resize(controlPointCount);

    auto controlPoints = mesh->GetControlPoints();
    
    // Accumulate normals for each control point
    std::vector<FbxVector4> normalSums(controlPointCount, FbxVector4(0, 0, 0, 0));
    
    int polygonCount = mesh->GetPolygonCount();
    
    // Iterate through all polygons
    for (int i = 0; i < polygonCount; i++) {
        int polygonSize = mesh->GetPolygonSize(i);
        if (polygonSize != 3) {
            std::println(stderr, "Warning: Polygon {} has {} vertices, expected 3, skipping", i + 1, polygonSize);
            continue;
		}
        
        // Iterate through each vertex of the polygon
        for (int j = 0; j < polygonSize; j++) {
            int currentVertexIndex = mesh->GetPolygonVertex(i, j);

			int prevVertexIndex = (j == 0) ? mesh->GetPolygonVertex(i, polygonSize - 1) : mesh->GetPolygonVertex(i, j - 1);
			int nextVertexIndex = (j == polygonSize - 1) ? mesh->GetPolygonVertex(i, 0) : mesh->GetPolygonVertex(i, j + 1);
            
			FbxVector4 currentVertex = controlPoints[currentVertexIndex];
			FbxVector4 prevVertex = controlPoints[prevVertexIndex];
			FbxVector4 nextVertex = controlPoints[nextVertexIndex];

            // Calculate angle through dot product
            FbxVector4 dir1 = prevVertex - currentVertex;
			FbxVector4 dir2 = nextVertex - currentVertex;
			dir1.Normalize();
            dir2.Normalize();
			float angle = std::acos(std::clamp(dir1.DotProduct(dir2) , -1.0, 1.0));

            // Get the normal of this vertex
            FbxVector4 normal;
            mesh->GetPolygonVertexNormal(i, j, normal);
            
            // Accumulate to the corresponding control point
            // Use angle as the weight of the normal
            normalSums[currentVertexIndex] += normal * angle;
        }
    }
    
    // Normalize
    for (int i = 0; i < controlPointCount; i++) {
        if (normalSums[i].Length() < 1e-6) {
            std::println("Warning: Control point {} has zero-length normal", i);
            smoothedNormals[i] = FbxVector4(0, 0, 1, 0);
        } else {
            normalSums[i].Normalize();
            smoothedNormals[i] = normalSums[i];
        }
    }
    
    std::println("  Computed smoothed normals for {} control points", controlPointCount);
}

// Convert smoothed normal to vertex color (normal range [-1, 1] maps to color range [0, 1])
FbxColor NormalToColor(const FbxVector4& normal) {
    // Map normal range [-1, 1] to color range [0, 1]
    double r = (normal[0] + 1.0) * 0.5;
    double g = (normal[1] + 1.0) * 0.5;
    double b = (normal[2] + 1.0) * 0.5;
    
    // Clamp to valid range
    r = std::max(0.0, std::min(1.0, r));
    g = std::max(0.0, std::min(1.0, g));
    b = std::max(0.0, std::min(1.0, b));
    
    return FbxColor(r, g, b, 1.0);
}

// Add vertex color layer to mesh
void AddVertexColorsToMesh(FbxMesh* mesh, const std::vector<FbxVector4>& smoothedNormals) {
    if (!mesh) return;
    
    // Create vertex color element
    FbxGeometryElementVertexColor* vertexColorElement = mesh->CreateElementVertexColor();
    
    vertexColorElement->SetMappingMode(FbxGeometryElement::eByControlPoint);
    vertexColorElement->SetReferenceMode(FbxGeometryElement::eDirect);
    
    FbxLayerElementArrayTemplate<FbxColor>& colors = vertexColorElement->GetDirectArray();
    
    int controlPointCount = mesh->GetControlPointsCount();
    colors.Resize(controlPointCount);
    
    // Set color for each control point
    for (int i = 0; i < controlPointCount; i++) {
        // std::println("Vertex #{}, normals = {}", i+1, smoothedNormals[i]);
        colors.SetAt(i, NormalToColor(smoothedNormals[i]));
    }
    
    std::println("  Added vertex colors to {} control points", controlPointCount);
}

// Recursively process all mesh nodes
void ProcessMeshNodes(FbxNode* node, int& meshCount) {
    if (!node) return;
    
    FbxMesh* mesh = node->GetMesh();
    if (mesh) {
        meshCount++;
        std::println("Processing Mesh {}: {}", meshCount, node->GetName());
        std::println("  Polygon count: {}", mesh->GetPolygonCount());
        std::println("  Control point count: {}", mesh->GetControlPointsCount());
        
        // Compute smoothed normals
        std::vector<FbxVector4> smoothedNormals;
        ComputeSmoothedNormalsForMesh(mesh, smoothedNormals);
        
        // Add vertex colors
        AddVertexColorsToMesh(mesh, smoothedNormals);
    }
    
    // Recursively process child nodes
    for (int i = 0; i < node->GetChildCount(); i++) {
        ProcessMeshNodes(node->GetChild(i), meshCount);
    }
}

// Main processing function
bool ProcessFBXFile(const char* inputFile, const char* outputFile) {
    FbxManager* manager = nullptr;
    FbxIOSettings* ios = nullptr;
    
    if (!InitializeFBXSDK(manager, ios)) {
        return false;
    }
    
    // Load scene
    FbxScene* scene = LoadFBXScene(manager, inputFile);
    if (!scene) {
        DestroyFBXSDK(manager);
        return false;
    }
    
    // Process all meshes
    int meshCount = 0;
    FbxNode* rootNode = scene->GetRootNode();
    if (rootNode) {
        for (int i = 0; i < rootNode->GetChildCount(); i++) {
            ProcessMeshNodes(rootNode->GetChild(i), meshCount);
        }
    }
    
    std::println("Total meshes processed: {}", meshCount);
    
    if (meshCount == 0) {
        std::println(stderr, "Warning: No meshes found in the file!");
    }
    
    // Save scene
    bool result = SaveFBXScene(manager, scene, outputFile);
    
    // Cleanup
    scene->Destroy();
    DestroyFBXSDK(manager);
    
    return result;
}

int main(int argc, char** argv) {
    std::println("========================================");
    std::println("  FBX Smooth Normal to Vertex Color");
    std::println("========================================");
    
    if (argc < 3) {
        std::println("Usage: {} <input.fbx> <output.fbx>", argv[0]);
        std::println("");
        std::println("Description:");
        std::println("  Reads an FBX file, computes smoothed normals for all meshes,");
        std::println("  and stores them as vertex colors (RGB = XYZ normal).");
        std::println("");
        std::println("  Smoothed normals are calculated by averaging the normals of");
        std::println("  all face corners that reference the same control point.");
        return 1;
    }
    
    const char* inputFile = argv[1];
    const char* outputFile = argv[2];
    
    std::println("Input file:  {}", inputFile);
    std::println("Output file: {}", outputFile);
    std::println("");
    
    if (!ProcessFBXFile(inputFile, outputFile)) {
        std::println(stderr, "Processing failed!");
        return 1;
    }
    
    std::println("");
    std::println("Processing completed successfully!");
    return 0;
}
