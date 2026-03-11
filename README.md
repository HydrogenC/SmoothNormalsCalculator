# SmoothNormalsCalculator

This program calculates smooth normals for a model and stores the calculated results in vertex colors channel. Such techniques are useful for toon outline rendering (back-face expansion method). 

This project depends on [assimp](https://github.com/assimp/assimp), installed through `vcpkg`. Enable auto-include and auto-link in Visual Studio and install `assimp` with: 

```
vcpkg install assimp
```

