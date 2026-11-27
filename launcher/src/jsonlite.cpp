#include "jsonlite.h"

namespace exa {

std::string ExtractJsonStringValue(const std::string& json, const std::string& key)
{

    const std::string needle = std::string("\"") + key + "\"";

    const std::string::size_type keyPos = json.find(needle);
    if (keyPos == std::string::npos)
        return std::string();

    std::string::size_type pos = keyPos + needle.size();
    if (pos >= json.size())
        return std::string();

    const std::string::size_type colon = json.find(':', pos);
    if (colon == std::string::npos)
        return std::string();

    const std::string::size_type quoteOpen = json.find('"', colon + 1);
    if (quoteOpen == std::string::npos)
        return std::string();

    const std::string::size_type quoteClose = json.find('"', quoteOpen + 1);
    if (quoteClose == std::string::npos)
        return std::string();

    return json.substr(quoteOpen + 1, quoteClose - quoteOpen - 1);
}

}
