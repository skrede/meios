#include "admitted_roots.h"

#include "meios/io/source_stack.h"
#include "meios/io/source_handle.h"
#include "meios/io/package_source.h"
#include "meios/io/directory_source.h"

#include <filesystem>
#include <system_error>

namespace meios::detail
{

void admit_document(root_set &set, const std::filesystem::path &document)
{
    if(document.empty())
        return;
    const std::filesystem::path named = absolute_base(document);
    admit(set, named.parent_path(), true);
    std::error_code error;
    const std::filesystem::path real = std::filesystem::weakly_canonical(named, error);
    if(!error)
        admit(set, real.parent_path());
    else
        set.failures.push_back({named.parent_path().lexically_normal(), operation_failure{operation_kind::canonicalize, error}});
}

void admit_package_roots(root_set &set, const std::vector<std::filesystem::path> &roots, bool with_manifests)
{
    for(const std::filesystem::path &root : roots)
    {
        admit(set, root);
        if(with_manifests && !root.empty())
            for(const std::filesystem::path &manifest : manifest_directories(absolute_base(root)))
                admit(set, manifest);
    }
}

void admit_layers(root_set &set, source_stack &sources)
{
    for(source_handle &layer : sources.layers())
        if(layer.names_paths())
            for(const std::filesystem::path &directory : stated_directories(layer))
                admit(set, directory);
    admit_unpacked(set, sources);
}

void admit_unpacked(root_set &set, source_stack &sources)
{
    set.trees.clear();
    for(const source_handle &layer : sources.layers())
        if(const held_tree tree = unpacked_by(layer))
            set.trees.push_back(*tree);
}

root_set joined(root_set first, const root_set &second)
{
    first.roots.insert(first.roots.end(), second.roots.begin(), second.roots.end());
    first.failures.insert(first.failures.end(), second.failures.begin(), second.failures.end());
    first.trees.insert(first.trees.end(), second.trees.begin(), second.trees.end());
    return first;
}

}
