cmake_minimum_required(VERSION 3.21)
project(BarcodeReader VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia MultimediaWidgets PrintSupport)

# ---------------------------------------------------------------------------
# Product module (member 1) - plain C++, no Qt
# ---------------------------------------------------------------------------
add_library(ProductModule STATIC
    src/Category.cpp
    src/CategoryFileHandler.cpp
    src/CategoryManager.cpp
    src/Product.h
    src/Product.cpp
    src/ProductFileHandler.h
    src/ProductFileHandler.cpp
    src/ProductManager.h
    src/ProductManager.cpp
)
target_include_directories(ProductModule PUBLIC ${CMAKE_SOURCE_DIR}/src)

# ---------------------------------------------------------------------------
# Order module (member 3) - plain C++, no Qt, no dependency on ProductModule
# ---------------------------------------------------------------------------
add_library(OrderModule STATIC
    src/IProductCatalog.h
    src/IStockAdjuster.h
    src/IOrderRepository.h
    src/OrderTime.h
    src/OrderTypes.h
    src/OrderResult.h
    src/OrderItem.h
    src/OrderItem.cpp
    src/Order.h
    src/Order.cpp
    src/OrderIdGenerator.h
    src/OrderIdGenerator.cpp
    src/OrderStockService.h
    src/OrderStockService.cpp
    src/EditApproval.h
    src/EditApproval.cpp
    src/OrderEditPolicy.h
    src/OrderEditPolicy.cpp
    src/OrderManager.h
    src/OrderManager.cpp
    src/OrderEditService.h
    src/OrderEditService.cpp
)
target_include_directories(OrderModule PUBLIC ${CMAKE_SOURCE_DIR}/src)

# Adapter that connects the two modules (ProductManager -> IProductCatalog / IStockAdjuster)
add_library(OrderProductAdapter STATIC
    src/ProductManagerCatalog.h
    src/ProductManagerCatalog.cpp
    src/ProductManagerStock.h
)
target_link_libraries(OrderProductAdapter PUBLIC OrderModule ProductModule)

# ---------------------------------------------------------------------------
# Billing & File Management module (member 4) - plain C++, no Qt
# ---------------------------------------------------------------------------
add_library(BillingModule STATIC
    src/AtomicFileUtil.h
    src/HashFileUtil.h
    src/DateUtil.h
    src/Bill.h
    src/Bill.cpp
    src/OrderFileHandler.h
    src/OrderFileHandler.cpp
    src/BillFileHandler.h
    src/BillFileHandler.cpp
    src/BillingManager.h
    src/BillingManager.cpp
    src/BillDetail.h
    src/BillDetail.cpp
    src/BillDetailFileHandler.h
    src/BillDetailFileHandler.cpp
    src/Season.h
    src/Season.cpp
    src/SeasonFileHandler.h
    src/SeasonFileHandler.cpp
    src/SeasonManager.h
    src/SeasonManager.cpp
    src/ReportManager.h
    src/ReportManager.cpp
)
target_include_directories(BillingModule PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(BillingModule PUBLIC ProductModule OrderModule)

# Adapter that connects the order module to the order files (OrderFileHandler -> IOrderRepository)
# and keeps edit-approval requests in EditApproval.txt
add_library(OrderStorageAdapter STATIC
    src/OrderFileRepository.h
    src/OrderFileRepository.cpp
    src/EditApprovalFileStore.h
    src/EditApprovalFileStore.cpp
)
target_link_libraries(OrderStorageAdapter PUBLIC OrderModule BillingModule)

# Locate Product.txt whether it sits in Product_module/ or at the repo root
if(EXISTS "${CMAKE_SOURCE_DIR}/Product_module/Product.txt")
    set(PRODUCT_DATA_FILE "${CMAKE_SOURCE_DIR}/Product_module/Product.txt")
else()
    set(PRODUCT_DATA_FILE "${CMAKE_SOURCE_DIR}/Product.txt")
endif()

# Copies Product.txt next to a target's executable so it can be opened at runtime
function(copy_product_data target)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND}
            "-DPRODUCT_SOURCE=${PRODUCT_DATA_FILE}"
            "-DPRODUCT_DEST=$<TARGET_FILE_DIR:${target}>/Product.txt"
            -P "${CMAKE_SOURCE_DIR}/cmake/CopyProductDataIfMissing.cmake")
endfunction()

# ---------------------------------------------------------------------------
# Main Qt application
# ---------------------------------------------------------------------------
qt_add_executable(BarcodeReader
    app/main.cpp

    # Main window
    app/mainwindow.h
    app/mainwindow.cpp

    # Login and authentication
    app/userrole.h
    app/credentialstore.h
    app/credentialstore.cpp
    app/logindialog.h
    app/logindialog.cpp

    # Manager workspace
    app/dashboardtab.h
    app/dashboardtab.cpp
    app/inventorytab.h
    app/inventorytab.cpp
    app/categorytab.h
    app/categorytab.cpp

    # Existing POS
    app/postab.h
    app/postab.cpp
    app/billdialog.h
    app/billdialog.cpp
    app/productdetails.h
    app/productdetails.cpp
    app/generatetab.h
    app/generatetab.cpp
    app/readtab.h
    app/readtab.cpp
    app/cameradialog.h
    app/cameradialog.cpp
    app/orderstab.h
    app/orderstab.cpp
    app/editapprovalstab.h
    app/editapprovalstab.cpp
    app/ProductTab.h
    app/ProductTab.cpp
    app/SeasonTab.h
    app/SeasonTab.cpp
    app/ReportsTab.h
    app/ReportsTab.cpp
    # Core logic (member 2)
    src/Barcode_Encoder.cpp
    src/Barcode_Encoder.h
    src/Barcode_Decoder.cpp
    src/Barcode_Decoder.h
    src/Barcode_Tabels.h

    # Image scanner (member 4)
    src/ImageScanner.cpp
    src/ImageScanner.h
)

target_include_directories(BarcodeReader PRIVATE ${CMAKE_SOURCE_DIR}/src)

target_link_libraries(BarcodeReader PRIVATE
    Qt6::Widgets
    Qt6::Multimedia
    Qt6::MultimediaWidgets
    Qt6::PrintSupport
    ProductModule
    OrderModule
    OrderProductAdapter
    BillingModule
    OrderStorageAdapter
)
copy_product_data(BarcodeReader)

# ---------------------------------------------------------------------------
# Tests (no Qt needed) - run with ctest, or run each executable
# ---------------------------------------------------------------------------
enable_testing()

add_executable(ProductTest src/test_products.cpp)
target_link_libraries(ProductTest PRIVATE ProductModule)
copy_product_data(ProductTest)
add_test(NAME ProductTest COMMAND ProductTest)

add_executable(OrderManagerTest tests/OrderManagerTest.cpp)
target_link_libraries(OrderManagerTest PRIVATE OrderModule)
add_test(NAME OrderManagerTest COMMAND OrderManagerTest)

add_executable(OrderIntegrationTest tests/OrderIntegrationTest.cpp)
target_link_libraries(OrderIntegrationTest PRIVATE OrderProductAdapter)
copy_product_data(OrderIntegrationTest)
set(ORDER_INTEGRATION_TEST_DIR "${CMAKE_BINARY_DIR}/test-data/order-integration")
file(MAKE_DIRECTORY "${ORDER_INTEGRATION_TEST_DIR}")
configure_file("${PRODUCT_DATA_FILE}" "${ORDER_INTEGRATION_TEST_DIR}/Product.txt" COPYONLY)
add_test(NAME OrderIntegrationTest COMMAND OrderIntegrationTest
         WORKING_DIRECTORY "${ORDER_INTEGRATION_TEST_DIR}")

# Increment 3: editing existing orders (in-memory fakes, no files)
add_executable(OrderEditTest tests/OrderEditTest.cpp)
target_link_libraries(OrderEditTest PRIVATE OrderModule)
add_test(NAME OrderEditTest COMMAND OrderEditTest)

# Increment 3: editing with the real Order/Product/Approval files (creates and removes temp files)
add_executable(OrderEditStorageTest tests/OrderEditStorageTest.cpp)
target_link_libraries(OrderEditStorageTest PRIVATE OrderStorageAdapter OrderProductAdapter)
add_test(NAME OrderEditStorageTest COMMAND OrderEditStorageTest
         WORKING_DIRECTORY $<TARGET_FILE_DIR:OrderEditStorageTest>)

add_executable(BillingTest tests/BillingTest.cpp)
target_link_libraries(BillingTest PRIVATE BillingModule OrderProductAdapter)
copy_product_data(BillingTest)
add_test(NAME BillingTest COMMAND BillingTest
         WORKING_DIRECTORY $<TARGET_FILE_DIR:BillingTest>)

add_executable(OrderPersistenceTest tests/OrderPersistenceTest.cpp)
target_link_libraries(OrderPersistenceTest PRIVATE BillingModule OrderProductAdapter)
copy_product_data(OrderPersistenceTest)
add_test(NAME OrderPersistenceTest COMMAND OrderPersistenceTest
         WORKING_DIRECTORY $<TARGET_FILE_DIR:OrderPersistenceTest>)
