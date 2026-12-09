#include <meios/io.h>

#include <meios/diagnostic/log_sink.h>

#include <string>
#include <fstream>
#include <iostream>
#include <optional>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace
{

enum class lookup_answer
{
    hit,
    miss,
    refusal,
    failure
};

std::filesystem::path write_package()
{
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "meios_directory_source_example";
    std::error_code ec;
    std::filesystem::create_directories(root / "arm_description" / "urdf", ec);
    std::filesystem::create_directories(root / "arm_description" / "meshes", ec);
    std::ofstream(root / "arm_description" / "urdf" / "arm.urdf")
        << "<robot name=\"arm\"><link name=\"base_link\"/></robot>\n";
    std::ofstream(root / "arm_description" / "meshes" / "base.obj") << "v 0 0 0\n";
    return root;
}

lookup_answer answer_of(const meios::source_lookup_result &result)
{
    if(!result)
        return result.error().operation == meios::operation_kind::contain ? lookup_answer::refusal
                                                                          : lookup_answer::failure;
    return *result ? lookup_answer::hit : lookup_answer::miss;
}

void report(const meios::source_lookup_result &result, lookup_answer answer, std::string_view what)
{
    std::cout << what << ": ";
    if(answer == lookup_answer::hit)
        std::cout << (*result)->path() << '\n';
    else if(answer == lookup_answer::miss)
        std::cout << "no asset -- a miss\n";
    else if(answer == lookup_answer::refusal)
        std::cout << "refused -- " << meios::to_string(result.error().operation) << " ("
                  << result.error().native.message() << ")\n";
    else
        std::cout << "the lookup could not be carried out -- " << meios::to_string(result.error().operation)
                  << " failed with " << result.error().native.message() << '\n';
}

lookup_answer looked_up(meios::directory_source &source, std::string_view relative, std::string_view what)
{
    const meios::source_lookup_result result = source.try_locate("arm_description", relative);
    const lookup_answer answer = answer_of(result);
    report(result, answer, what);
    return answer;
}

bool resolved_to_a_real_file(const std::optional<meios::resolved_asset> &found)
{
    if(!found)
        return false;
    std::cout << "package://arm_description/urdf/arm.urdf resolved to " << found->path() << '\n';
    std::error_code ec;
    return std::filesystem::exists(found->path(), ec);
}

bool resolved_as_specified(bool on_disk, lookup_answer missed, lookup_answer refused)
{
    if(!on_disk)
        std::cout << "the entry that exists did not resolve to a file that is really there\n";
    else if(missed != lookup_answer::miss)
        std::cout << "the absent entry did not come back as a miss\n";
    else if(refused != lookup_answer::refusal)
        std::cout << "the source given no root did not refuse\n";
    else
        return true;
    return false;
}

}

int main()
{
    const std::filesystem::path root = write_package();
    meios::log_sink_s log(std::cout);

    meios::directory_source source(root, log);
    const bool on_disk = resolved_to_a_real_file(source.locate("arm_description", "urdf/arm.urdf"));
    const lookup_answer missed = looked_up(source, "urdf/gripper.urdf", "an entry the package does not hold");

    // A source given no root contains nothing, so it refuses an ordinary reference: the miss is an empty
    // asset, the refusal a contain failure on the error arm.
    meios::directory_source unrooted(std::filesystem::path{}, log);
    const lookup_answer refused =
        looked_up(unrooted, "urdf/arm.urdf", "the same entry through a source given no root");

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    return resolved_as_specified(on_disk, missed, refused) ? 0 : 1;
}
