package com.example

import run.endive.runtime.*
import run.endive.wasi.WasiExitException
import run.endive.wasi.WasiOptions
import run.endive.wasi.WasiPreview1
import run.endive.wasm.Parser
import run.endive.wasm.types.FunctionType
import run.endive.wasm.types.ValType
import java.io.ByteArrayOutputStream
import java.nio.file.Path

private val MODULE by lazy {
    Thread.currentThread().contextClassLoader
        .getResourceAsStream("lua/lua.wasm")
        ?.use(Parser::parse)
        ?: error("Missing bundled resource: lua/lua.wasm")
}

fun ExportFunction.single(vararg args: Long): Long {
    return apply(*args)[0]
}

fun ExportFunction.iSingle(vararg args: Long): Int {
    return apply(*args)[0].toInt()
}

fun ExportFunction.applyForString(memory: Memory, vararg args: Long): String {
    val ptr = apply(*args)[0].toInt()
    return memory.readCString(ptr)
}

fun String.newPtr(instance: Instance, memory: Memory): Long {
    val alloc = instance.export("alloc");
    val ptr = alloc.iSingle(this.length.toLong() + 1)
    memory.writeCString(ptr, this)
    return ptr.toLong()
}

fun main() {

    var globalMem: Memory? = null

    val stdout = ByteArrayOutputStream()
    val wasi = WasiPreview1.builder()
        .withOptions(
            WasiOptions.builder()
                .withArguments(listOf("jvm-lua"))
                .withDirectory("/", Path.of("."))
                .withStdout(stdout)
                .build()
        )
        .build()

    // define host function
    val hostFn = HostFunction(
        "env", // module name (must match Lua import)
        "jvm_add", // function name
        FunctionType.of(
            listOf(ValType.I32, ValType.I32),
            listOf(ValType.I32)
        ),
    ) { _, args ->
        longArrayOf(args.sum())
    }

    val luaPrint = HostFunction(
        "env", // module name (must match Lua import)
        "jvm_print", // function name
        FunctionType.of(
            listOf(ValType.I32, ValType.I32),
            listOf()
        ),
    ) { _, args ->
        println(globalMem?.readCString(args.first().toInt()))
        longArrayOf()
    }

    val imports = ImportValues.builder()
        .addFunction(*wasi.toHostFunctions())
        .addFunction(hostFn)
        .addFunction(luaPrint)
        .build()

    try {
        // val module = LuaRuntimeMachineFactory.load()
        val instance = Instance.builder(MODULE)
            .withImportValues(imports)
            // .withMachineFactory(LuaRuntimeMachineFactory::create)
            .build()

        val luaInit = instance.export("lua_init")
        val luaEval = instance.export("lua_eval")
        val luaGet = instance.export("lua_get")
        val luaGetString = instance.export("lua_get_string")

        val luaStatePtr = luaInit.apply()[0]

        val memory = instance.memory()

        globalMem = memory

        val dealloc = instance.export("dealloc")

        val codePtr = """
           magic_number = 42
           message = "Hello world from WASI LUA!"
        
           function multiply(x, y)
              return x * y
           end
          
        """.newPtr(instance, memory)

        luaEval.single(luaStatePtr, codePtr)

        // invoke function that defined in JVM side
        luaEval.iSingle(
            luaStatePtr,
            """print("The result is: " .. multiply(jvm_add(10, 20), 42))""".newPtr(instance, memory)
        )

        // get variable `magic_number`
        val aPtr = "magic_number".newPtr(instance, memory)
        println(luaGet.single(luaStatePtr, aPtr))
        dealloc.apply(aPtr)

        // get string variable `msg`
        val strPtr = "message".newPtr(instance, memory)
        println(luaGetString.applyForString(memory, luaStatePtr, strPtr.toLong()))
        dealloc.apply(strPtr)

    } catch (e: WasiExitException) {
        if (e.exitCode() != 0) error("Lua exited with code ${e.exitCode()}")
    }
}
