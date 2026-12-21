from haylen.native.linked_library_list import LinkedLibraryList


class LinkedLibraryListTest:
    def test_adds_every_linked_library_with_its_symbols(self):
        source = LinkedLibraryList.source({"native-test-static": ("native_test_add", "native_test_scale"), "vendor": ("vendor_open",)})

        assert 'extern "C" void native_test_add();' in source
        assert 'extern "C" void vendor_open();' in source
        assert "void AppNativeLibraries::add(NativeLibraries& libraries) {" in source
        assert (
            '    libraries.addLinked("native-test-static", {{"native_test_add", reinterpret_cast<void*>(&native_test_add)}, {"native_test_scale", reinterpret_cast<void*>(&native_test_scale)}});'
            in source
        )
        assert '    libraries.addLinked("vendor", {{"vendor_open", reinterpret_cast<void*>(&vendor_open)}});' in source

    def test_an_app_without_linked_libraries_adds_none(self):
        source = LinkedLibraryList.source({})

        assert "void AppNativeLibraries::add(NativeLibraries&) {}" in source
        assert "extern" not in source and "addLinked" not in source
