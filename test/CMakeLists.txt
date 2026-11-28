find_package(Qt6 REQUIRED COMPONENTS Test)

enable_testing(true)
add_custom_target(check COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure)

include_directories("../src")

set(testFiles
    testalgorithm.cpp
    testbittorrentpeeraddress.cpp
    testbittorrenttorrentdescriptor.cpp
    testbittorrenttrackerentry.cpp
    testconceptsexplicitlyconvertibleto.cpp
    testconceptsstringable.cpp
    testglobal.cpp
    testhttprequestparser.cpp
    testorderedset.cpp
    testpath.cpp
    testremotesearch.cpp
    testremoterss.cpp
    testremotepreferences.cpp
    testremotesession.cpp
    testrssautodownloadrule.cpp
    testutilsbytearray.cpp
    testutilscompare.cpp
    testutilsdatetime.cpp
    testutilsdict.cpp
    testutilsfs.cpp
    testutilsgzip.cpp
    testutilshashvalue.cpp
    testutilsio.cpp
    testutilsmisc.cpp
    testutilsnet.cpp
    testutilsnumber.cpp
    testutilsstring.cpp
    testutilsversion.cpp
)

set(webUITestFiles
    testwebuirequestorigin.cpp
    testwebuitranslationutils.cpp
)

if (WEBUI)
    list(APPEND testFiles ${webUITestFiles})
endif()

foreach(testFile ${testFiles})
    get_filename_component(testFilename "${testFile}" NAME_WLE)

    add_executable("${testFilename}" "${testFile}")
    target_link_libraries("${testFilename}" PRIVATE Qt::Test qbt_base)
    if (testFile IN_LIST webUITestFiles)
        target_link_libraries("${testFilename}" PRIVATE qbt_webui)
    endif()

    add_test(NAME "${testFilename}" COMMAND "${testFilename}")

    add_dependencies(check "${testFilename}")
endforeach()

if (REMOTECLIENT)
    add_executable(testremoteserver
        testremoteserver.cpp
        ../src/gui/remoteclient/remoteclient.cpp
    )
    target_link_libraries(testremoteserver PRIVATE Qt::Test Qt::Network qbt_base)
    add_test(NAME testremoteserver COMMAND testremoteserver)
    add_dependencies(check testremoteserver)

    find_package(Qt6 ${minQt6Version} QUIET COMPONENTS WebEngineWidgets)
    if (Qt6WebEngineWidgets_FOUND)
        add_executable(testremoteclientintegration
            testremoteclientintegration.cpp
            ../src/gui/remoteclient/remoteclient.cpp
            ../src/gui/remoteclient/remoteconnectdialog.cpp
            ../src/gui/remoteclient/remoteclientwindow.cpp
        )
        target_link_libraries(testremoteclientintegration PRIVATE
            Qt::Test Qt::Network Qt::Widgets Qt::WebEngineWidgets qbt_base
        )
        add_test(NAME testremoteclientintegration COMMAND testremoteclientintegration)
        set_tests_properties(testremoteclientintegration PROPERTIES ENVIRONMENT
            "QT_QPA_PLATFORM=offscreen;QTWEBENGINE_DISABLE_SANDBOX=1;QTWEBENGINE_CHROMIUM_FLAGS=--disable-gpu")
        add_dependencies(check testremoteclientintegration)
    endif()
endif()
