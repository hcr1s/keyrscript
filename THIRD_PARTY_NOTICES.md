# Third-party notices

Senda's source is MIT licensed; see [LICENSE](LICENSE). The Windows binary built with Zig 0.17.1 statically links compiler and C/C++ runtime support. Their separate license texts are included here and in the release archive:

- [Zig compiler runtime](licenses/zig.txt), MIT, copyright Zig contributors.
- LLVM [libc++](licenses/libcxx.txt), [libc++abi](licenses/libcxxabi.txt), and [libunwind](licenses/libunwind.txt), Apache 2.0 with LLVM exceptions and notices included in those files.
- [MinGW-w64 runtime and headers](licenses/mingw-w64.txt), Zope Public License 2.1 with the exceptions described in its license.

These are build/runtime components, not separately installed dependencies. The release executable also imports DLLs supplied by Windows.

The license files were copied unchanged from the [official Zig 0.17.1 Windows x64 distribution](https://ziglang.org/download/0.17.1/zig-x86_64-windows-0.17.1.zip), SHA-256 `b03f477a1943673e02aca0f570e8030dffd536ce1f45cbc4d3326ec31159562e`.
