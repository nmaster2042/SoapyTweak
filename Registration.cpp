#include "SoapyTweak.hpp"

static SoapySDR::KwargsList findTweak(const SoapySDR::Kwargs &args) {
    static thread_local bool in_find = false;
    if (in_find) return {};
    if (args.count("driver") && args.at("driver") != "tweak") return {};

    in_find = true;
    SoapySDR::Kwargs query = args;
    query.erase("driver");
    query.erase("label");
    if (query.count("target_driver")) {
        query["driver"] = query["target_driver"];
        query.erase("target_driver");
    }

    SoapySDR::KwargsList results;
    for (const auto &entry : SoapySDR::Registry::listFindFunctions()) {
        const std::string &drv = entry.first;
        if (drv == "tweak" || drv == "audio" || drv == "null") continue;
        if (query.count("driver") && query.at("driver") != drv) continue;

        for (auto item : entry.second(query)) {
            std::string orig_driver = item.count("driver") ? item["driver"] : drv;
            std::string orig_label = item.count("label") ? item["label"] : orig_driver;

            item["target_driver"] = orig_driver;
            item["driver"] = "tweak";
            item["label"] = "[SoapyTweak] " + orig_label;
            results.push_back(item);
        }
    }
    in_find = false;
    return results;
}

static SoapySDR::Device *makeTweak(const SoapySDR::Kwargs &args) {
    return new SoapyTweakDevice(args);
}

static SoapySDR::Registry registerTweak("tweak", &findTweak, &makeTweak, SOAPY_SDR_ABI_VERSION);
