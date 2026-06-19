You want to use WebAssembly in JVM but don't want to use wasmtime binding via JNI, here is the experiment that I use to
explore Endive, [Endive](https://endive.run) is a JVM-native WebAssembly (Wasm) runtime designed to execute Wasm modules
without relying on JNI (Java Native Interface) or platform-specific native binaries.

### Here is what I archived in this experiment:

- Compile Lua to wasm32-wasip1
- Call Endive host function (Kotlin) in Lua code, JVM → C binding (compiled to Wasm) → Lua
- Get Lua variable value (number/string) in Endive host
- Call Lua function from Endive host

You can even compile to native executable by Graal `native-image` for better startup time.

### Building

- Update WASI_SDK="$HOME/wasi-sdk-32.0-arm64-macos" to match with your system (lua-wasi/build.sh)
- Prebuilt R wasm is available in src/main/resources/lua/lua.wasm

```bash
# with maven
cd lua-wasi && ./build.sh && cd -
mvn clean compile exec:java

# with native-image
mvn -Pnative package -DskipTests 2>&1
```

### Result
```bash
time java -jar ./target/jvm-wasm-1.0-SNAPSHOT.jar
The result is: 1260
42
Hello world from WASI LUA!
java -jar ./target/jvm-wasm-1.0-SNAPSHOT.jar  1.12s user 0.09s system 214% cpu 0.563 total

-------------------------------------------------------------

time ./target/jvm-wasm 
The result is: 1260
42
Hello world from WASI LUA!
./target/jvm-wasm  0.13s user 0.03s system 86% cpu 0.187 total

# check App.kt for more details
```

### Hacking
- Change the code in lua-wasi/lua_bridge.c and rebuilt