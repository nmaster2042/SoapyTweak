#pragma once

#include <SoapySDR/Device.hpp>
#include <SoapySDR/Registry.hpp>
#include <SoapySDR/Logger.hpp>
#include <string>
#include <vector>
#include <mutex>

#define SOAPYTWEAK_SOCK_PATH "/tmp/soapytweak.sock"

struct CachedSetting {
    std::string key;
    std::string name;
    std::string desc;
    int type;
    std::string val;
    std::string def_val;
    std::vector<std::string> options;
    std::vector<std::string> optionNames;
};

class SoapyTweakDevice : public SoapySDR::Device {
private:
    SoapySDR::Device *_dev;

public:
    explicit SoapyTweakDevice(const SoapySDR::Kwargs &args);
    ~SoapyTweakDevice() override;

    // Identification
    std::string getDriverKey() const override;
    std::string getHardwareKey() const override;
    SoapySDR::Kwargs getHardwareInfo() const override;

    // Channels & Frontend
    void setFrontendMapping(const int dir, const std::string &mapping) override;
    std::string getFrontendMapping(const int dir) const override;
    size_t getNumChannels(const int dir) const override;
    SoapySDR::Kwargs getChannelInfo(const int dir, const size_t channel) const override;
    bool getFullDuplex(const int dir, const size_t channel) const override;

    // Streams
    std::vector<std::string> getStreamFormats(const int dir, const size_t channel) const override;
    std::string getNativeStreamFormat(const int dir, const size_t channel, double &fullScale) const override;
    SoapySDR::ArgInfoList getStreamArgsInfo(const int dir, const size_t channel) const override;
    SoapySDR::Stream *setupStream(const int dir, const std::string &format, const std::vector<size_t> &channels, const SoapySDR::Kwargs &args) override;
    void closeStream(SoapySDR::Stream *stream) override;
    size_t getStreamMTU(SoapySDR::Stream *stream) const override;
    int activateStream(SoapySDR::Stream *stream, const int flags, const long long timeNs, const size_t numElems) override;
    int deactivateStream(SoapySDR::Stream *stream, const int flags, const long long timeNs) override;
    int readStream(SoapySDR::Stream *stream, void * const *buffs, const size_t numElems, int &flags, long long &timeNs, const long timeoutUs) override;
    int writeStream(SoapySDR::Stream *stream, const void * const *buffs, const size_t numElems, int &flags, const long long timeNs, const long timeoutUs) override;
    int readStreamStatus(SoapySDR::Stream *stream, size_t &chanMask, int &flags, long long &timeNs, const long timeoutUs) override;

    // Antennas & DC/IQ Balance
    std::vector<std::string> listAntennas(const int dir, const size_t channel) const override;
    void setAntenna(const int dir, const size_t channel, const std::string &name) override;
    std::string getAntenna(const int dir, const size_t channel) const override;
    bool hasDCOffsetMode(const int dir, const size_t channel) const override;
    void setDCOffsetMode(const int dir, const size_t channel, const bool automatic) override;
    bool getDCOffsetMode(const int dir, const size_t channel) const override;
    bool hasDCOffset(const int dir, const size_t channel) const override;
    void setDCOffset(const int dir, const size_t channel, const std::complex<double> &offset) override;
    std::complex<double> getDCOffset(const int dir, const size_t channel) const override;
    bool hasIQBalance(const int dir, const size_t channel) const override;
    void setIQBalance(const int dir, const size_t channel, const std::complex<double> &balance) override;
    std::complex<double> getIQBalance(const int dir, const size_t channel) const override;

    // Gains
    std::vector<std::string> listGains(const int dir, const size_t channel) const override;
    bool hasGainMode(const int dir, const size_t channel) const override;
    void setGainMode(const int dir, const size_t channel, const bool automatic) override;
    bool getGainMode(const int dir, const size_t channel) const override;
    void setGain(const int dir, const size_t channel, const double value) override;
    void setGain(const int dir, const size_t channel, const std::string &name, const double value) override;
    double getGain(const int dir, const size_t channel) const override;
    double getGain(const int dir, const size_t channel, const std::string &name) const override;
    SoapySDR::Range getGainRange(const int dir, const size_t channel) const override;
    SoapySDR::Range getGainRange(const int dir, const size_t channel, const std::string &name) const override;

    // Frequency & Tuning
    void setFrequency(const int dir, const size_t channel, const double frequency, const SoapySDR::Kwargs &args) override;
    void setFrequency(const int dir, const size_t channel, const std::string &name, const double frequency, const SoapySDR::Kwargs &args) override;
    double getFrequency(const int dir, const size_t channel) const override;
    double getFrequency(const int dir, const size_t channel, const std::string &name) const override;
    std::vector<std::string> listFrequencies(const int dir, const size_t channel) const override;
    SoapySDR::RangeList getFrequencyRange(const int dir, const size_t channel) const override;
    SoapySDR::RangeList getFrequencyRange(const int dir, const size_t channel, const std::string &name) const override;
    SoapySDR::ArgInfoList getFrequencyArgsInfo(const int dir, const size_t channel) const override;

    // Sample Rate & Bandwidth
    void setSampleRate(const int dir, const size_t channel, const double rate) override;
    double getSampleRate(const int dir, const size_t channel) const override;
    std::vector<double> listSampleRates(const int dir, const size_t channel) const override;
    SoapySDR::RangeList getSampleRateRange(const int dir, const size_t channel) const override;
    void setBandwidth(const int dir, const size_t channel, const double bw) override;
    double getBandwidth(const int dir, const size_t channel) const override;
    std::vector<double> listBandwidths(const int dir, const size_t channel) const override;
    SoapySDR::RangeList getBandwidthRange(const int dir, const size_t channel) const override;

    // Clock & Time
    void setMasterClockRate(const double rate) override;
    double getMasterClockRate() const override;
    SoapySDR::RangeList getMasterClockRates() const override;
    std::vector<std::string> listClockSources() const override;
    void setClockSource(const std::string &source) override;
    std::string getClockSource() const override;
    std::vector<std::string> listTimeSources() const override;
    void setTimeSource(const std::string &source) override;
    std::string getTimeSource() const override;
    bool hasHardwareTime(const std::string &what) const override;
    long long getHardwareTime(const std::string &what) const override;
    void setHardwareTime(const long long timeNs, const std::string &what) override;

    // Custom Settings
    SoapySDR::ArgInfoList getSettingInfo() const override;
    void writeSetting(const std::string &key, const std::string &value) override;
    std::string readSetting(const std::string &key) const override;
    SoapySDR::ArgInfoList getSettingInfo(const int dir, const size_t channel) const override;
    void writeSetting(const int dir, const size_t channel, const std::string &key, const std::string &value) override;
    std::string readSetting(const int dir, const size_t channel, const std::string &key) const override;
};
