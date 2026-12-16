#ifndef LRI_CONTROL_PANEL_HDF_UTILS_H
#define LRI_CONTROL_PANEL_HDF_UTILS_H

#include <sstream>
#include <stacktrace>
#include <utility>
#include <vector>

#include "hdf5.h"

#include "EventLog.h"

#include "hardware/HardwareQualifier.h"

namespace LRI::RCI::hdf {
    using HidCloseFunction = herr_t (*)(hid_t);
    using FormatVersion = size_t;

    constexpr FormatVersion LATEST_FMT_VER = 1;

    template<HidCloseFunction cfunc>
    class Whid_t {
        hid_t hid;

    public:
        explicit Whid_t(hid_t hid) : hid(hid) {}
        Whid_t(const Whid_t&) = delete;
        Whid_t(Whid_t&& o) noexcept : hid(o.hid) { o.hid = 0; }
        ~Whid_t() {
            if(hid > 0) cfunc(hid);
        }

        Whid_t& operator=(const Whid_t&) = delete;

        Whid_t& operator=(Whid_t&& o) noexcept {
            if(this == &o) return *this;
            if(hid > 0) cfunc(hid);
            hid = o.hid;
            o.hid = 0;
            return *this;
        }

        hid_t operator()() const { return hid; }
    };

    struct SerializableHWQ {
        uint8_t devclass;
        uint8_t id;
        const char* name;

        SerializableHWQ() = default;
        SerializableHWQ(const HardwareQualifier& qual, const char* name) :
            devclass(qual.devclass), id(qual.id), name(name) {}
        [[nodiscard]] HardwareQualifier toQual() const { return {static_cast<RCP_DeviceClass>(devclass), id}; }
    };

    struct SerializableError {
        HostTime htime;
        int level;
        const char* str;

        explicit SerializableError(const Error& e) : htime(e.htime), level(e.level), str(e.error.c_str()) {}
        SerializableError() = default;
        [[nodiscard]] Error toError() const { return {static_cast<Error::Level>(level), str, htime}; }
    };

    struct SerializableReadReq {
        HostTime htime;
        uint8_t devclass;
        uint8_t id;
        explicit SerializableReadReq(const std::pair<HostTime, HardwareQualifier>& rr) :
            htime(rr.first), devclass(rr.second.devclass), id(rr.second.id) {}
        SerializableReadReq() = default;
        [[nodiscard]] std::pair<HostTime, HardwareQualifier> toReadReq() const {
            return {htime, {static_cast<RCP_DeviceClass>(devclass), id}};
        }
    };

    struct SerializableTare {
        HostTime htime;
        uint8_t devclass;
        uint8_t id;
        uint8_t channel;
        float off;
        explicit SerializableTare(const TareReq& t) :
            htime(t.htime), devclass(t.ch.devclass), id(t.ch.id), channel(t.ch.channel), off(t.offset) {}
        SerializableTare() = default;
        [[nodiscard]] TareReq toTareReq() const {
            return {htime, {static_cast<RCP_DeviceClass>(devclass), id, channel}, off};
        }
    };

    using DSet = Whid_t<H5Dclose>;
    using Space = Whid_t<H5Sclose>;
    using Type = Whid_t<H5Tclose>;
    using Group = Whid_t<H5Gclose>;
    using File = Whid_t<H5Fclose>;
    using Attribute = Whid_t<H5Aclose>;

    void disableHDFErrorPrinting();
    FILE* createHDFOutputStream();

    struct HDFError : std::exception {
        std::stacktrace strace;
        std::string hdf_error;

        explicit HDFError(bool printError = true, std::stacktrace strace = std::stacktrace::current()) :
            strace(std::move(strace)) {
            if(printError) {
                FILE* printer = createHDFOutputStream();
                H5Eprint(H5E_DEFAULT, printer);
                rewind(printer);
                char* buf = new char[128 + 1];
                std::stringstream str;
                size_t read = 0;

                while((read = fread(buf, sizeof(char), 128, printer)) > 0) {
                    buf[read] = 0;
                    str << buf;
                }

                hdf_error = str.str();
                delete[] buf;
                fclose(printer);
            }
        }

        ~HDFError() override = default;
    };

    struct FileIOError : HDFError {
        std::filesystem::path errpath;
        explicit FileIOError(std::filesystem::path errpath) : errpath(std::move(errpath)) {}
        ~FileIOError() override = default;
    };

    struct FormatError : HDFError {
        FormatVersion formatVersion;
        explicit FormatError(FormatVersion formatVersion) : HDFError(false), formatVersion(formatVersion) {}
        ~FormatError() override = default;
    };

    struct ElementNE : HDFError {
        std::string elmName;
        explicit ElementNE(std::string elmName) : HDFError(false), elmName(std::move(elmName)) {}
        ~ElementNE() override = default;
    };

    struct DimensionMismatch : HDFError {
        size_t expected;
        size_t real;
        DimensionMismatch(size_t expected, size_t real) : HDFError(false), expected(expected), real(real) {}
        ~DimensionMismatch() override = default;
    };

    struct TypeMismatch : HDFError {
        ~TypeMismatch() override = default;
    };

    void checkDSetType(const DSet& dset, const Type& type);
    std::vector<const char*> cstrVector(const std::vector<std::string>& v);

    template<typename T>
    struct TypeMaker {};

    template<>
    struct TypeMaker<const char*> {
        static Type makeType() {
            hid_t vstr = H5Tcopy(H5T_C_S1);
            H5Tset_size(vstr, H5T_VARIABLE);
            return Type{vstr};
        }
    };

    // Doubles as the HostTime implementation
    template<>
    struct TypeMaker<FormatVersion> {
        static Type makeType() { return Type{H5Tcopy(H5T_NATIVE_UINT64)}; }
    };

    template<>
    struct TypeMaker<uint8_t> {
        static Type makeType() { return Type{H5Tcopy(H5T_NATIVE_UINT8)}; }
    };

    template<>
    struct TypeMaker<float> {
        static Type makeType() { return Type{H5Tcopy(H5T_NATIVE_FLOAT)}; }
    };

    template<>
    struct TypeMaker<TargetTime> {
        static Type makeType() { return Type{H5Tcopy(H5T_NATIVE_UINT32)}; }
    };

    template<>
    struct TypeMaker<CombinedTime> {
        static Type makeType() {
            hid_t ctime = H5Tcreate(H5T_COMPOUND, sizeof(CombinedTime));
            H5Tinsert(ctime, "htime", HOFFSET(CombinedTime, htime), H5T_NATIVE_UINT64);
            H5Tinsert(ctime, "ttime", HOFFSET(CombinedTime, ttime), H5T_NATIVE_UINT32);
            return Type{ctime};
        }
    };

    template<>
    struct TypeMaker<SerializableHWQ> {
        static Type makeType(const Type& vstr) {
            hid_t temp = H5Tcreate(H5T_COMPOUND, sizeof(SerializableHWQ));
            H5Tinsert(temp, "devclass", HOFFSET(SerializableHWQ, devclass), H5T_NATIVE_UINT8);
            H5Tinsert(temp, "id", HOFFSET(SerializableHWQ, id), H5T_NATIVE_UINT8);
            H5Tinsert(temp, "name", HOFFSET(SerializableHWQ, name), vstr());
            return Type{temp};
        }
    };

    template<>
    struct TypeMaker<SerializableError> {
        static Type makeType(const Type& htime, const Type& vstr) {
            hid_t temp = H5Tcreate(H5T_COMPOUND, sizeof(SerializableError));
            H5Tinsert(temp, "htime", HOFFSET(SerializableError, htime), htime());
            H5Tinsert(temp, "level", HOFFSET(SerializableError, level), H5T_NATIVE_INT);
            H5Tinsert(temp, "str", HOFFSET(SerializableError, str), vstr());
            return Type{temp};
        }
    };

    template<>
    struct TypeMaker<SerializableReadReq> {
        static Type makeType(const Type& htime) {
            hid_t temp = H5Tcreate(H5T_COMPOUND, sizeof(SerializableReadReq));
            H5Tinsert(temp, "htime", HOFFSET(SerializableReadReq, htime), htime());
            H5Tinsert(temp, "devclass", HOFFSET(SerializableReadReq, devclass), H5T_NATIVE_UINT8);
            H5Tinsert(temp, "id", HOFFSET(SerializableReadReq, id), H5T_NATIVE_UINT8);
            return Type{temp};
        }
    };

    template<>
    struct TypeMaker<SerializableTare> {
        static Type makeType(const Type& htime) {
            hid_t temp = H5Tcreate(H5T_COMPOUND, sizeof(SerializableTare));
            H5Tinsert(temp, "htime", HOFFSET(SerializableTare, htime), htime());
            H5Tinsert(temp, "devclass", HOFFSET(SerializableTare, devclass), H5T_NATIVE_UINT8);
            H5Tinsert(temp, "id", HOFFSET(SerializableTare, id), H5T_NATIVE_UINT8);
            H5Tinsert(temp, "channel", HOFFSET(SerializableTare, channel), H5T_NATIVE_UINT8);
            H5Tinsert(temp, "offset", HOFFSET(SerializableTare, off), H5T_NATIVE_FLOAT);
            return Type{temp};
        }
    };

    template<typename T>
    Space spaceFromVector(const std::vector<T>& data) {
        hsize_t dims[1] = {data.size()};
        return Space{H5Screate_simple(1, dims, nullptr)};
    }

    void qualsIntoH5(hid_t destination, const char* name, const std::set<HardwareQualifier>& quals,
                     const std::map<HardwareQualifier, std::string>& qnames);

    template<typename T>
    void vectorIntoH5(hid_t destination, const char* name, const std::vector<T>& data, const Space& space);

    template<>
    void vectorIntoH5(hid_t destination, const char* name, const std::vector<Error>& data, const Space& space);

    template<>
    void vectorIntoH5(hid_t destination, const char* name,
                      const std::vector<std::pair<HostTime, HardwareQualifier>>& data, const Space& space);

    template<>
    void vectorIntoH5(hid_t destination, const char* name, const std::vector<TareReq>& data, const Space& space);

    template<>
    void vectorIntoH5(hid_t destination, const char* name, const std::vector<HostTime>& data, const Space& space);

    template<>
    void vectorIntoH5(hid_t destination, const char* name, const std::vector<CombinedTime>& data, const Space& space);

    template<>
    void vectorIntoH5(hid_t destination, const char* name, const std::vector<uint8_t>& data, const Space& space);

    template<>
    void vectorIntoH5(hid_t destination, const char* name, const std::vector<float>& data, const Space& space);

    template<>
    void vectorIntoH5(hid_t destination, const char* name, const std::vector<std::string>& data, const Space& space);

    template<typename T>
    void vectorIntoH5(hid_t destination, const char* name, const std::vector<T>& data) {
        Space space = spaceFromVector(data);
        vectorIntoH5(destination, name, data, space);
    }

    void qualsFromH5(hid_t location, const char* name, std::set<HardwareQualifier>& quals,
                     std::map<HardwareQualifier, std::string>& qnames);

    template<typename T>
    void vectorFromH5(const DSet& set, std::vector<T>& data);

    template<>
    void vectorFromH5(const DSet& set, std::vector<Error>& data);

    template<>
    void vectorFromH5(const DSet& set, std::vector<std::pair<HostTime, HardwareQualifier>>& data);

    template<>
    void vectorFromH5(const DSet& set, std::vector<TareReq>& data);

    template<>
    void vectorFromH5(const DSet& set, std::vector<HostTime>& data);

    template<>
    void vectorFromH5(const DSet& set, std::vector<CombinedTime>& data);

    template<>
    void vectorFromH5(const DSet& set, std::vector<uint8_t>& data);

    template<>
    void vectorFromH5(const DSet& set, std::vector<float>& data);

    template<>
    void vectorFromH5(const DSet& set, std::vector<std::string>& data);

    template<typename T>
    void vectorFromH5(hid_t location, const char* name, std::vector<T>& data) {
        DSet set{H5Dopen(location, name, H5P_DEFAULT)};
        if(set() < 0) throw ElementNE(name);
        vectorFromH5(set, data);
    }


    // template<typename T>
    // void vectorFromH5(const DSet& dset, std::vector<T>& data, const Type& type) {
    //     checkDSetType(dset, type);
    //
    //     Space space{H5Dget_space(dset())};
    //     hsize_t dim = H5Sget_simple_extent_ndims(space());
    //     if(dim != 1) throw DimensionMismatch(1, dim);
    //     H5Sget_simple_extent_dims(space(), &dim, nullptr);
    //
    //     if(dim > 0) {
    //         data.assign(dim, T{});
    //         H5Dread(dset(), type(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &data[0]);
    //     }
    // }
    //
    // template<typename T>
    // void vectorFromH5(hid_t location, const char* name, std::vector<T>& data, const Type& type) {
    //     DSet dset{H5Dopen(location, name, H5P_DEFAULT)};
    //     if(dset() < 0) throw ElementNE(name);
    //     vectorFromH5(dset, data, type);
    // }
    //
    // template<>
    // void vectorFromH5<std::string>(hid_t location, const char* name, std::vector<std::string>& data, const Type&
    // type);
    //
    template<typename T>
    void addScalarAttribute(hid_t location, const char* name, const T& data) {
        Space space{H5Screate(H5S_SCALAR)};
        Type type{TypeMaker<T>::makeType()};
        Attribute attr{H5Acreate(location, name, type(), space(), H5P_DEFAULT, H5P_DEFAULT)};
        H5Awrite(attr(), type(), &data);
    }

    template<>
    void addScalarAttribute(hid_t location, const char* name, const std::string& data);

    template<typename T>
    void getScalarAttribute(hid_t location, const char* name, T& data) {
        Type type{TypeMaker<T>::makeType()};
        Attribute attr{H5Aopen(location, name, H5P_DEFAULT)};
        if(attr() < 0) throw ElementNE(name);
        if(H5Aread(attr(), type(), &data) < 0) throw std::runtime_error("bad h5a read");
    }

    template<>
    void getScalarAttribute(hid_t location, const char* name, std::string& data);
} // namespace LRI::RCI::hdf

#endif // LRI_CONTROL_PANEL_HDF_UTILS_H
