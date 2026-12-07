cmake_minimum_required(VERSION 3.16)

project(Central_Ar_Condicionado VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Quick SerialPort Test QuickTest)
find_package(Qt6${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2)

qt_standard_project_setup(REQUIRES 6.7)   # RectangularShadow (QtQuick.Effects) exige 6.7

# Tema é um singleton (pragma Singleton): precisa ser marcado antes do qt_add_qml_module.
set_source_files_properties(qml/Tema.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# 1. Apontar o executável para a pasta src/
qt_add_executable(appCentral_Ar_Condicionado
    src/main.cpp
)

# 2. Separar as camadas de QML e C++ nos arquivos
qt_add_qml_module(appCentral_Ar_Condicionado
    URI Central_Ar_Condicionado
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/EstadoSalas.qml
        qml/BarraLateral.qml
        qml/PaginaSalas.qml
        qml/PaginaAutomacoes.qml
        qml/CartaoSala.qml
        qml/PaginaTopologia.qml
        qml/PaginaCodigos.qml
        qml/logica.js
        qml/Tema.qml
        qml/Cartao.qml
        qml/Botao.qml
        qml/Selo.qml
        qml/Indicador.qml
        qml/ItemMenu.qml
        qml/Seletor.qml
    RESOURCES
            qml/icon.svg
            qml/img/ponte.svg
            qml/img/no_ar.svg
    SOURCES
        src/receivedata.h src/receivedata.cpp
        src/senddata.h src/senddata.cpp
        src/savedata.h src/savedata.cpp
        src/estadomalha.h src/estadomalha.cpp
        src/pacotessinc.h src/pacotessinc.cpp
        src/codigosir.h src/codigosir.cpp
)

# 3. Propriedades do executável
set_target_properties(appCentral_Ar_Condicionado PROPERTIES
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

# 4. Linkar as bibliotecas
target_link_libraries(appCentral_Ar_Condicionado
    PRIVATE Qt6::Quick Qt6::SerialPort
    Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Gui
        Qt${QT_VERSION_MAJOR}::Qml
        Qt${QT_VERSION_MAJOR}::Quick
        Qt${QT_VERSION_MAJOR}::QuickControls2
)

add_custom_target(Scripts_Python SOURCES scripts/saci_ci.py)

# 5. CÓPIA DO SCRIPT PYTHON (Essencial)
# Copia o script para o mesmo diretório onde o executável do Qt será gerado,
# resolvendo problemas de "arquivo não encontrado" ao usar o QProcess.
file(COPY scripts/saci_ci.py DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

# Testes unitários (Qt Test)
enable_testing()
qt_add_executable(tst_estadomalha tests/tst_estadomalha.cpp src/estadomalha.cpp)
target_link_libraries(tst_estadomalha PRIVATE Qt6::Core Qt6::Test)
add_test(NAME tst_estadomalha COMMAND tst_estadomalha)
qt_add_executable(tst_pacotessinc tests/tst_pacotessinc.cpp src/pacotessinc.cpp src/codigosir.cpp)
target_link_libraries(tst_pacotessinc PRIVATE Qt6::Core Qt6::Test)
add_test(NAME tst_pacotessinc COMMAND tst_pacotessinc)
qt_add_executable(tst_codigosir tests/tst_codigosir.cpp src/codigosir.cpp)
target_link_libraries(tst_codigosir PRIVATE Qt6::Core Qt6::Test)
add_test(NAME tst_codigosir COMMAND tst_codigosir)
qt_add_executable(tst_savedata tests/tst_savedata.cpp src/savedata.cpp src/codigosir.cpp)
target_include_directories(tst_savedata PRIVATE src)
target_link_libraries(tst_savedata PRIVATE Qt6::Core Qt6::Test)
add_test(NAME tst_savedata COMMAND tst_savedata)

qt_add_executable(tst_qml tests/tst_qml.cpp)
target_compile_definitions(tst_qml PRIVATE QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/qml")
target_link_libraries(tst_qml PRIVATE Qt6::QuickTest Qt6::Qml)
add_test(NAME tst_qml COMMAND tst_qml)

# 6. Instalação
include(GNUInstallDirs)
install(TARGETS appCentral_Ar_Condicionado
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
