#include <meios/source_zip/zip_source.h>

#include <meios/diagnostic/log_sink.h>

#include <string>
#include <iostream>

int main()
{
    // The end of central directory record alone, which is what an archive of no entries is.
    const std::string archive = std::string("PK\x05\x06", 4) + std::string(18, '\0');

    meios::log_sink log;
    const meios::zip_source source(meios::zip_input::bytes(archive, "empty.zip"), meios::zip_layout::by_folder(), log);
    std::cout << "zip-consumer: opened=" << (source.opened() ? "TRUE" : "FALSE") << std::endl;
    return source.opened() ? 0 : 1;
}
