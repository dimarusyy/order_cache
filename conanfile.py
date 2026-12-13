from conan import ConanFile
from conan.tools.cmake import CMakeToolchain


class OrderCacheConan(ConanFile):
    name = "ordercache"
    version = "1.0"
    settings = "os", "compiler", "build_type", "arch"
    options = {"shared": [True, False]}
    default_options = {"shared": False}
    exports_sources = "OrderCache.h", "OrderCache.cpp", "CMakeLists.txt"

    def layout(self):
        self.folders.source = "."
        self.folders.build = "build"
        self.folders.generators = "build/generators"

    def generate(self):
        tc = CMakeToolchain(self)
        tc.generate()
