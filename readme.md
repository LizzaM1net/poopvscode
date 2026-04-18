### Test extension

```sh
code --extensionDevelopmentPath=$(pwd)/extension
```

### Build package

```sh
cd extension
vsce package --allow-missing-repository --skip-license --allow-star-activation
```


### Build injector using cosmopolitan

```sh
cmake -Bbuild_cosmo -GNinja -DCMAKE_TOOLCHAIN_FILE=cosmopolitan-toolchain.cmake
cd build_cosmo
ninja
```