#include "SoapyTweak.hpp"
#include <SoapySDR/Constants.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <cstring>
#include <cstdio>
#include <stdexcept>

#ifndef SOAPYTWEAK_VERSION
#define SOAPYTWEAK_VERSION "1.3.0"
#endif

static SoapySDR::Device *active_dev = nullptr;
static std::recursive_mutex dev_mutex;
static bool cache_valid = false;
static std::string cached_driver;
static std::string cached_hardware;
static std::string cached_serial;
static double cached_sample_rate = 0.0;
static std::vector<std::string> cached_antennas;
static std::string cached_antenna;
static std::string default_antenna;
static std::vector<CachedSetting> cached_settings;

static std::string escape_json(const std::string &s) {
    std::string out;
    for (char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "";
        else out += c;
    }
    return out;
}

static void build_cache_locked() {
    if (!active_dev || cache_valid) return;
    try {
        cached_driver = active_dev->getDriverKey();
        cached_hardware = active_dev->getHardwareKey();
        SoapySDR::Kwargs hw_info = active_dev->getHardwareInfo();
        cached_serial = hw_info.count("serial") ? hw_info["serial"] : "";

        try {
            cached_sample_rate = active_dev->getSampleRate(SOAPY_SDR_RX, 0);
        } catch (...) {
            cached_sample_rate = 0.0;
        }

        // RX Antennas (channel 0)
        cached_antennas.clear();
        cached_antenna.clear();
        default_antenna.clear();
        try {
            cached_antennas = active_dev->listAntennas(SOAPY_SDR_RX, 0);
            if (!cached_antennas.empty()) {
                cached_antenna = active_dev->getAntenna(SOAPY_SDR_RX, 0);
                if (cached_antenna.empty()) cached_antenna = cached_antennas[0];
                default_antenna = cached_antenna;
            }
        } catch (...) {}

        // Custom Settings
        SoapySDR::ArgInfoList info = active_dev->getSettingInfo();
        cached_settings.clear();

        for (size_t i = 0; i < info.size(); i++) {
            CachedSetting cs;
            cs.key = info[i].key;
            cs.name = info[i].name.empty() ? info[i].key : info[i].name;
            cs.desc = info[i].description;
            cs.type = (int)info[i].type;
            cs.def_val = info[i].value;
            cs.options = info[i].options;
            cs.optionNames = info[i].optionNames;
            try {
                cs.val = active_dev->readSetting(info[i].key);
            } catch (...) {
                cs.val = info[i].value;
            }
            cached_settings.push_back(cs);
        }
        cache_valid = true;
    } catch (...) {
        cache_valid = false;
    }
}

static std::string get_settings_json() {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    if (!active_dev) return "{\"active\":false}\n";

    if (!cache_valid) {
        build_cache_locked();
        if (!cache_valid) return "{\"active\":false}\n";
    }

    char sr_buf[64];
    std::snprintf(sr_buf, sizeof(sr_buf), "%.0f", cached_sample_rate);

    std::string json = "{\"active\":true,\"version\":\"" + escape_json(SOAPYTWEAK_VERSION)
    + "\",\"driver\":\"" + escape_json(cached_driver)
    + "\",\"hardware\":\"" + escape_json(cached_hardware)
    + "\",\"serial\":\"" + escape_json(cached_serial)
    + "\",\"sample_rate\":" + std::string(sr_buf)
    + ",\"antenna\":\"" + escape_json(cached_antenna)
    + "\",\"default_antenna\":\"" + escape_json(default_antenna)
    + "\",\"antennas\":[";

    for (size_t i = 0; i < cached_antennas.size(); i++) {
        json += "\"" + escape_json(cached_antennas[i]) + "\"";
        if (i + 1 < cached_antennas.size()) json += ",";
    }

    json += "],\"settings\":[";

    for (size_t i = 0; i < cached_settings.size(); i++) {
        const auto &cs = cached_settings[i];
        json += "{\"key\":\"" + escape_json(cs.key) + "\","
        +  "\"name\":\"" + escape_json(cs.name) + "\","
        +  "\"desc\":\"" + escape_json(cs.desc) + "\","
        +  "\"type\":" + std::to_string(cs.type) + ","
        +  "\"val\":\"" + escape_json(cs.val) + "\","
        +  "\"default\":\"" + escape_json(cs.def_val) + "\","
        +  "\"options\":[";
        for (size_t j = 0; j < cs.options.size(); j++) {
            json += "\"" + escape_json(cs.options[j]) + "\"";
            if (j + 1 < cs.options.size()) json += ",";
        }
        json += "],\"optionNames\":[";
        for (size_t j = 0; j < cs.optionNames.size(); j++) {
            json += "\"" + escape_json(cs.optionNames[j]) + "\"";
            if (j + 1 < cs.optionNames.size()) json += ",";
        }
        json += "]}";
        if (i + 1 < cached_settings.size()) json += ",";
    }
    json += "]}\n";
    return json;
}

static void *gui_server(void *) {
    unlink(SOAPYTWEAK_SOCK_PATH);
    int server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd < 0) return nullptr;

    struct sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    std::strcpy(addr.sun_path, SOAPYTWEAK_SOCK_PATH);

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        close(server_fd);
        return nullptr;
    }
    listen(server_fd, 5);

    char buf[1024];
    while (true) {
        int client_fd = accept(server_fd, nullptr, nullptr);
        if (client_fd < 0) continue;

        ssize_t n = read(client_fd, buf, sizeof(buf) - 1);
        if (n > 0) {
            buf[n] = '\0';
            buf[std::strcspn(buf, "\r\n")] = 0;
            if (std::strcmp(buf, "LIST") == 0) {
                std::string res = get_settings_json();
                ssize_t w = send(client_fd, res.c_str(), res.size(), MSG_NOSIGNAL);
                (void)w;
            } else if (std::strncmp(buf, "SET_ANTENNA ", 12) == 0) {
                std::string ant(buf + 12);
                std::lock_guard<std::recursive_mutex> lock(dev_mutex);
                if (active_dev && !ant.empty()) {
                    try {
                        active_dev->setAntenna(SOAPY_SDR_RX, 0, ant);
                        usleep(20000);
                        cached_antenna = ant;
                        ssize_t w = send(client_fd, "OK\n", 3, MSG_NOSIGNAL);
                        (void)w;
                    } catch (...) {}
                }
            } else if (std::strncmp(buf, "SET ", 4) == 0) {
                char *kv = buf + 4;
                char *eq = std::strchr(kv, '=');
                if (eq) {
                    *eq = '\0';
                    std::string key(kv);
                    std::string val(eq + 1);
                    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
                    if (active_dev) {
                        try {
                            active_dev->writeSetting(key, val);
                            usleep(20000);
                            for (auto &cs : cached_settings) {
                                if (cs.key == key) {
                                    cs.val = val;
                                    break;
                                }
                            }
                            ssize_t w = send(client_fd, "OK\n", 3, MSG_NOSIGNAL);
                            (void)w;
                        } catch (...) {}
                    }
                }
            }
        }
        close(client_fd);
    }
    return nullptr;
}

static void ensure_server_started() {
    static bool started = false;
    if (!started) {
        pthread_t tid;
        pthread_create(&tid, nullptr, gui_server, nullptr);
        pthread_detach(tid);
        started = true;
    }
}

SoapyTweakDevice::SoapyTweakDevice(const SoapySDR::Kwargs &args) {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    SoapySDR::Kwargs target_args = args;
    target_args.erase("driver");
    target_args.erase("label");
    if (target_args.count("target_driver")) {
        target_args["driver"] = target_args["target_driver"];
        target_args.erase("target_driver");
    }
    _dev = SoapySDR::Device::make(target_args);
    if (!_dev) throw std::runtime_error("SoapyTweak: failed to open target device");

    active_dev = _dev;
    cache_valid = false;
    build_cache_locked();
    ensure_server_started();
}

SoapyTweakDevice::~SoapyTweakDevice() {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    if (active_dev == _dev) {
        active_dev = nullptr;
        cache_valid = false;
    }
    if (_dev) SoapySDR::Device::unmake(_dev);
}

// Identification
std::string SoapyTweakDevice::getDriverKey() const { return _dev->getDriverKey(); }
std::string SoapyTweakDevice::getHardwareKey() const { return _dev->getHardwareKey(); }
SoapySDR::Kwargs SoapyTweakDevice::getHardwareInfo() const {
    SoapySDR::Kwargs info = _dev->getHardwareInfo();
    info["tweak_version"] = SOAPYTWEAK_VERSION;
    return info;
}

// Channels & Frontend
void SoapyTweakDevice::setFrontendMapping(const int dir, const std::string &mapping) { _dev->setFrontendMapping(dir, mapping); }
std::string SoapyTweakDevice::getFrontendMapping(const int dir) const { return _dev->getFrontendMapping(dir); }
size_t SoapyTweakDevice::getNumChannels(const int dir) const { return _dev->getNumChannels(dir); }
SoapySDR::Kwargs SoapyTweakDevice::getChannelInfo(const int dir, const size_t channel) const { return _dev->getChannelInfo(dir, channel); }
bool SoapyTweakDevice::getFullDuplex(const int dir, const size_t channel) const { return _dev->getFullDuplex(dir, channel); }

// Streams
std::vector<std::string> SoapyTweakDevice::getStreamFormats(const int dir, const size_t channel) const { return _dev->getStreamFormats(dir, channel); }
std::string SoapyTweakDevice::getNativeStreamFormat(const int dir, const size_t channel, double &fullScale) const { return _dev->getNativeStreamFormat(dir, channel, fullScale); }
SoapySDR::ArgInfoList SoapyTweakDevice::getStreamArgsInfo(const int dir, const size_t channel) const { return _dev->getStreamArgsInfo(dir, channel); }
SoapySDR::Stream *SoapyTweakDevice::setupStream(const int dir, const std::string &format, const std::vector<size_t> &channels, const SoapySDR::Kwargs &args) {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    return _dev->setupStream(dir, format, channels, args);
}
void SoapyTweakDevice::closeStream(SoapySDR::Stream *stream) {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    _dev->closeStream(stream);
}
size_t SoapyTweakDevice::getStreamMTU(SoapySDR::Stream *stream) const { return _dev->getStreamMTU(stream); }
int SoapyTweakDevice::activateStream(SoapySDR::Stream *stream, const int flags, const long long timeNs, const size_t numElems) {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    return _dev->activateStream(stream, flags, timeNs, numElems);
}
int SoapyTweakDevice::deactivateStream(SoapySDR::Stream *stream, const int flags, const long long timeNs) {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    return _dev->deactivateStream(stream, flags, timeNs);
}
int SoapyTweakDevice::readStream(SoapySDR::Stream *stream, void * const *buffs, const size_t numElems, int &flags, long long &timeNs, const long timeoutUs) {
    return _dev->readStream(stream, buffs, numElems, flags, timeNs, timeoutUs);
}
int SoapyTweakDevice::writeStream(SoapySDR::Stream *stream, const void * const *buffs, const size_t numElems, int &flags, const long long timeNs, const long timeoutUs) {
    return _dev->writeStream(stream, buffs, numElems, flags, timeNs, timeoutUs);
}
int SoapyTweakDevice::readStreamStatus(SoapySDR::Stream *stream, size_t &chanMask, int &flags, long long &timeNs, const long timeoutUs) {
    return _dev->readStreamStatus(stream, chanMask, flags, timeNs, timeoutUs);
}

// Antennas & DC/IQ Balance
std::vector<std::string> SoapyTweakDevice::listAntennas(const int dir, const size_t channel) const { return _dev->listAntennas(dir, channel); }
void SoapyTweakDevice::setAntenna(const int dir, const size_t channel, const std::string &name) {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    _dev->setAntenna(dir, channel, name);
    if (dir == SOAPY_SDR_RX && channel == 0 && active_dev == _dev) {
        cached_antenna = name;
    }
}
std::string SoapyTweakDevice::getAntenna(const int dir, const size_t channel) const { return _dev->getAntenna(dir, channel); }
bool SoapyTweakDevice::hasDCOffsetMode(const int dir, const size_t channel) const { return _dev->hasDCOffsetMode(dir, channel); }
void SoapyTweakDevice::setDCOffsetMode(const int dir, const size_t channel, const bool automatic) { _dev->setDCOffsetMode(dir, channel, automatic); }
bool SoapyTweakDevice::getDCOffsetMode(const int dir, const size_t channel) const { return _dev->getDCOffsetMode(dir, channel); }
bool SoapyTweakDevice::hasDCOffset(const int dir, const size_t channel) const { return _dev->hasDCOffset(dir, channel); }
void SoapyTweakDevice::setDCOffset(const int dir, const size_t channel, const std::complex<double> &offset) { _dev->setDCOffset(dir, channel, offset); }
std::complex<double> SoapyTweakDevice::getDCOffset(const int dir, const size_t channel) const { return _dev->getDCOffset(dir, channel); }
bool SoapyTweakDevice::hasIQBalance(const int dir, const size_t channel) const { return _dev->hasIQBalance(dir, channel); }
void SoapyTweakDevice::setIQBalance(const int dir, const size_t channel, const std::complex<double> &balance) { _dev->setIQBalance(dir, channel, balance); }
std::complex<double> SoapyTweakDevice::getIQBalance(const int dir, const size_t channel) const { return _dev->getIQBalance(dir, channel); }

// Gains
std::vector<std::string> SoapyTweakDevice::listGains(const int dir, const size_t channel) const { return _dev->listGains(dir, channel); }
bool SoapyTweakDevice::hasGainMode(const int dir, const size_t channel) const { return _dev->hasGainMode(dir, channel); }
void SoapyTweakDevice::setGainMode(const int dir, const size_t channel, const bool automatic) {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    _dev->setGainMode(dir, channel, automatic);
}
bool SoapyTweakDevice::getGainMode(const int dir, const size_t channel) const { return _dev->getGainMode(dir, channel); }
void SoapyTweakDevice::setGain(const int dir, const size_t channel, const double value) {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    _dev->setGain(dir, channel, value);
}
void SoapyTweakDevice::setGain(const int dir, const size_t channel, const std::string &name, const double value) {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    _dev->setGain(dir, channel, name, value);
}
double SoapyTweakDevice::getGain(const int dir, const size_t channel) const { return _dev->getGain(dir, channel); }
double SoapyTweakDevice::getGain(const int dir, const size_t channel, const std::string &name) const { return _dev->getGain(dir, channel, name); }
SoapySDR::Range SoapyTweakDevice::getGainRange(const int dir, const size_t channel) const { return _dev->getGainRange(dir, channel); }
SoapySDR::Range SoapyTweakDevice::getGainRange(const int dir, const size_t channel, const std::string &name) const { return _dev->getGainRange(dir, channel, name); }

// Frequency & Tuning
void SoapyTweakDevice::setFrequency(const int dir, const size_t channel, const double frequency, const SoapySDR::Kwargs &args) {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    _dev->setFrequency(dir, channel, frequency, args);
}
void SoapyTweakDevice::setFrequency(const int dir, const size_t channel, const std::string &name, const double frequency, const SoapySDR::Kwargs &args) {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    _dev->setFrequency(dir, channel, name, frequency, args);
}
double SoapyTweakDevice::getFrequency(const int dir, const size_t channel) const { return _dev->getFrequency(dir, channel); }
double SoapyTweakDevice::getFrequency(const int dir, const size_t channel, const std::string &name) const { return _dev->getFrequency(dir, channel, name); }
std::vector<std::string> SoapyTweakDevice::listFrequencies(const int dir, const size_t channel) const { return _dev->listFrequencies(dir, channel); }
SoapySDR::RangeList SoapyTweakDevice::getFrequencyRange(const int dir, const size_t channel) const { return _dev->getFrequencyRange(dir, channel); }
SoapySDR::RangeList SoapyTweakDevice::getFrequencyRange(const int dir, const size_t channel, const std::string &name) const { return _dev->getFrequencyRange(dir, channel, name); }
SoapySDR::ArgInfoList SoapyTweakDevice::getFrequencyArgsInfo(const int dir, const size_t channel) const { return _dev->getFrequencyArgsInfo(dir, channel); }

// Sample Rate & Bandwidth
void SoapyTweakDevice::setSampleRate(const int dir, const size_t channel, const double rate) {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    _dev->setSampleRate(dir, channel, rate);
    if (dir == SOAPY_SDR_RX && channel == 0 && active_dev == _dev) {
        try {
            cached_sample_rate = _dev->getSampleRate(SOAPY_SDR_RX, 0);
        } catch (...) {
            cached_sample_rate = rate;
        }
    }
}
double SoapyTweakDevice::getSampleRate(const int dir, const size_t channel) const { return _dev->getSampleRate(dir, channel); }
std::vector<double> SoapyTweakDevice::listSampleRates(const int dir, const size_t channel) const { return _dev->listSampleRates(dir, channel); }
SoapySDR::RangeList SoapyTweakDevice::getSampleRateRange(const int dir, const size_t channel) const { return _dev->getSampleRateRange(dir, channel); }
void SoapyTweakDevice::setBandwidth(const int dir, const size_t channel, const double bw) {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    _dev->setBandwidth(dir, channel, bw);
}
double SoapyTweakDevice::getBandwidth(const int dir, const size_t channel) const { return _dev->getBandwidth(dir, channel); }
std::vector<double> SoapyTweakDevice::listBandwidths(const int dir, const size_t channel) const { return _dev->listBandwidths(dir, channel); }
SoapySDR::RangeList SoapyTweakDevice::getBandwidthRange(const int dir, const size_t channel) const { return _dev->getBandwidthRange(dir, channel); }

// Clock & Time
void SoapyTweakDevice::setMasterClockRate(const double rate) { _dev->setMasterClockRate(rate); }
double SoapyTweakDevice::getMasterClockRate() const { return _dev->getMasterClockRate(); }
SoapySDR::RangeList SoapyTweakDevice::getMasterClockRates() const { return _dev->getMasterClockRates(); }
std::vector<std::string> SoapyTweakDevice::listClockSources() const { return _dev->listClockSources(); }
void SoapyTweakDevice::setClockSource(const std::string &source) { _dev->setClockSource(source); }
std::string SoapyTweakDevice::getClockSource() const { return _dev->getClockSource(); }
std::vector<std::string> SoapyTweakDevice::listTimeSources() const { return _dev->listTimeSources(); }
void SoapyTweakDevice::setTimeSource(const std::string &source) { _dev->setTimeSource(source); }
std::string SoapyTweakDevice::getTimeSource() const { return _dev->getTimeSource(); }
bool SoapyTweakDevice::hasHardwareTime(const std::string &what) const { return _dev->hasHardwareTime(what); }
long long SoapyTweakDevice::getHardwareTime(const std::string &what) const { return _dev->getHardwareTime(what); }
void SoapyTweakDevice::setHardwareTime(const long long timeNs, const std::string &what) { _dev->setHardwareTime(timeNs, what); }

// Custom Settings
SoapySDR::ArgInfoList SoapyTweakDevice::getSettingInfo() const { return _dev->getSettingInfo(); }
void SoapyTweakDevice::writeSetting(const std::string &key, const std::string &value) {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    _dev->writeSetting(key, value);
}
std::string SoapyTweakDevice::readSetting(const std::string &key) const {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    return _dev->readSetting(key);
}
SoapySDR::ArgInfoList SoapyTweakDevice::getSettingInfo(const int dir, const size_t channel) const { return _dev->getSettingInfo(dir, channel); }
void SoapyTweakDevice::writeSetting(const int dir, const size_t channel, const std::string &key, const std::string &value) {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    _dev->writeSetting(dir, channel, key, value);
}
std::string SoapyTweakDevice::readSetting(const int dir, const size_t channel, const std::string &key) const {
    std::lock_guard<std::recursive_mutex> lock(dev_mutex);
    return _dev->readSetting(dir, channel, key);
}
