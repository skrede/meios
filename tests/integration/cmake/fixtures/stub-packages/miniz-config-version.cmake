# Compatible with whatever is not newer, as the version file miniz installs is.
set(PACKAGE_VERSION 3.1.1)
if(NOT PACKAGE_VERSION VERSION_LESS PACKAGE_FIND_VERSION)
    set(PACKAGE_VERSION_COMPATIBLE TRUE)
endif()
