#include "data/hdf_utils.h"

#include <Windows.h>
#include <corecrt_io.h>
#include <fcntl.h>

namespace LRI::RCI::hdf {
    void disableHDFErrorPrinting() {
#ifndef RCIDEBUG
        H5Eset_auto(H5E_DEFAULT, nullptr, nullptr);
#endif
    }

    FILE* createHDFOutputStream() {
        char temp[MAX_PATH + 1];
        GetTempPath(MAX_PATH + 1, temp);
        HANDLE handle = INVALID_HANDLE_VALUE;
        int tries = 0;

        do {
            UINT rnum = rand();

            char tempFilePath[MAX_PATH + 1];
            GetTempFileName(temp, "", rnum, tempFilePath);
            handle = CreateFile(tempFilePath, GENERIC_READ | GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
        }
        while(handle == INVALID_HANDLE_VALUE && tries++ < 30);
        if(tries == 30) return nullptr;

        int fd = _open_osfhandle(reinterpret_cast<intptr_t>(handle), _O_RDWR);
        return _fdopen(fd, "r+");
    }

    void checkDSetType(const DSet& dset, const Type& type) {
        hid_t dtype = H5Dget_type(dset());
        if(!H5Tequal(dtype, type())) throw TypeMismatch();
    }

    std::vector<const char*> cstrVector(const std::vector<std::string>& v) {
        std::vector<const char*> csv;
        csv.reserve(v.size());
        for(const auto& str : v) csv.push_back(str.c_str());
        return csv;
    }

    void qualsIntoH5(hid_t destination, const char* name, const std::set<HardwareQualifier>& quals,
                     const std::map<HardwareQualifier, std::string>& qnames) {
        Type vstr_t{TypeMaker<const char*>::makeType()};
        Type hwq_t{TypeMaker<SerializableHWQ>::makeType(vstr_t)};

        hsize_t dims = quals.size();
        Space space{H5Screate_simple(1, &dims, nullptr)};
        DSet set{H5Dcreate(destination, name, hwq_t(), space(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};

        if(!quals.empty()) {
            std::vector<SerializableHWQ> squals;
            squals.reserve(quals.size());
            for(const auto& qual : quals) squals.emplace_back(qual, qnames.at(qual).c_str());
            H5Dwrite(set(), hwq_t(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &squals[0]);
        }
    }

    template<>
    void vectorIntoH5(hid_t destination, const char* name, const std::vector<Error>& data, const Space& space) {
        Type vstr_t{TypeMaker<const char*>::makeType()};
        Type htime_t{TypeMaker<HostTime>::makeType()};
        Type err_t{TypeMaker<SerializableError>::makeType(htime_t, vstr_t)};

        DSet set{H5Dcreate(destination, name, err_t(), space(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};

        if(!data.empty()) {
            std::vector<SerializableError> serrs;
            serrs.reserve(data.size());
            for(const auto& e : data) serrs.emplace_back(e);
            H5Dwrite(set(), err_t(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &serrs[0]);
        }
    }

    template<>
    void vectorIntoH5(hid_t destination, const char* name,
                      const std::vector<std::pair<HostTime, HardwareQualifier>>& data, const Space& space) {
        Type htime_t{TypeMaker<HostTime>::makeType()};
        Type srr_t{TypeMaker<SerializableReadReq>::makeType(htime_t)};

        DSet set{H5Dcreate(destination, name, srr_t(), space(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};

        if(!data.empty()) {
            std::vector<SerializableReadReq> srrs;
            srrs.reserve(data.size());
            for(const auto& r : data) srrs.emplace_back(r);
            H5Dwrite(set(), srr_t(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &srrs[0]);
        }
    }

    template<>
    void vectorIntoH5(hid_t destination, const char* name, const std::vector<TareReq>& data, const Space& space) {
        Type htime_t{TypeMaker<HostTime>::makeType()};
        Type stare_t{TypeMaker<SerializableTare>::makeType(htime_t)};

        DSet set{H5Dcreate(destination, name, stare_t(), space(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};

        if(!data.empty()) {
            std::vector<SerializableTare> srrs;
            srrs.reserve(data.size());
            for(const auto& t : data) srrs.emplace_back(t);
            H5Dwrite(set(), stare_t(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &srrs[0]);
        }
    }

    template<>
    void vectorIntoH5(hid_t destination, const char* name, const std::vector<HostTime>& data, const Space& space) {
        Type htime_t{TypeMaker<HostTime>::makeType()};
        DSet set{H5Dcreate(destination, name, htime_t(), space(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
        if(!data.empty()) H5Dwrite(set(), htime_t(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &data[0]);
    }

    template<>
    void vectorIntoH5(hid_t destination, const char* name, const std::vector<CombinedTime>& data, const Space& space) {
        Type ctime_t{TypeMaker<CombinedTime>::makeType()};
        DSet set{H5Dcreate(destination, name, ctime_t(), space(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
        if(!data.empty()) H5Dwrite(set(), ctime_t(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &data[0]);
    }

    template<>
    void vectorIntoH5(hid_t destination, const char* name, const std::vector<uint8_t>& data, const Space& space) {
        DSet set{H5Dcreate(destination, name, H5T_NATIVE_UINT8, space(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
        if(!data.empty()) H5Dwrite(set(), H5T_NATIVE_UINT8, H5S_ALL, H5S_ALL, H5P_DEFAULT, &data[0]);
    }

    template<>
    void vectorIntoH5(hid_t destination, const char* name, const std::vector<float>& data, const Space& space) {
        DSet set{H5Dcreate(destination, name, H5T_NATIVE_FLOAT, space(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
        if(!data.empty()) H5Dwrite(set(), H5T_NATIVE_FLOAT, H5S_ALL, H5S_ALL, H5P_DEFAULT, &data[0]);
    }

    template<>
    void vectorIntoH5(hid_t destination, const char* name, const std::vector<std::string>& data, const Space& space) {
        Type vstr_t{TypeMaker<const char*>::makeType()};
        DSet set{H5Dcreate(destination, name, vstr_t(), space(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
        if(!data.empty()) {
            auto cstra = cstrVector(data);
            H5Dwrite(set(), vstr_t(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &cstra[0]);
        }
    }

    template<>
    void vectorFromH5(const DSet& set, std::vector<SerializableHWQ>& data) {
        Type vstr_t{TypeMaker<const char*>::makeType()};
        Type hwq_t{TypeMaker<SerializableHWQ>::makeType(vstr_t)};
        checkDSetType(set, hwq_t);

        Space space{H5Dget_space(set())};
        hsize_t dim = H5Sget_simple_extent_ndims(space());
        if(dim != 1) throw DimensionMismatch(1, dim);
        H5Sget_simple_extent_dims(space(), &dim, nullptr);

        if(dim > 0) {
            std::vector<SerializableHWQ> tempbuf(dim);
            H5Dread(set(), hwq_t(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &tempbuf[0]);
        }
    }

    void qualsFromH5(hid_t location, const char* name, std::set<HardwareQualifier>& quals,
                     std::map<HardwareQualifier, std::string>& qnames) {
        DSet set{H5Dopen(location, name, H5P_DEFAULT)};
        if(set() < 0) throw ElementNE(name);

        Type vstr_t{TypeMaker<const char*>::makeType()};
        Type hwq_t{TypeMaker<SerializableHWQ>::makeType(vstr_t)};
        checkDSetType(set, hwq_t);

        Space space{H5Dget_space(set())};
        hsize_t dim = H5Sget_simple_extent_ndims(space());
        if(dim != 1) throw DimensionMismatch(1, dim);
        H5Sget_simple_extent_dims(space(), &dim, nullptr);

        if(dim > 0) {
            std::vector<SerializableHWQ> temp(dim);
            H5Dread(set(), hwq_t(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &temp[0]);

            for(const auto& squal : temp) {
                HardwareQualifier qual = squal.toQual();
                if(quals.contains(qual)) continue;
                qnames[qual] = squal.name;
                quals.emplace(qual);
            }

            H5Treclaim(hwq_t(), space(), H5P_DEFAULT, &temp[0]);
        }
    }

    template<>
    void vectorFromH5(const DSet& set, std::vector<Error>& data) {
        Type htime_t{TypeMaker<HostTime>::makeType()};
        Type vstr_t{TypeMaker<const char*>::makeType()};
        Type serr_t{TypeMaker<SerializableError>::makeType(htime_t, vstr_t)};
        checkDSetType(set, serr_t);

        Space space{H5Dget_space(set())};
        hsize_t dim = H5Sget_simple_extent_ndims(space());
        if(dim != 1) throw DimensionMismatch(1, dim);
        H5Sget_simple_extent_dims(space(), &dim, nullptr);

        if(dim > 0) {
            std::vector<SerializableError> temp(dim);
            H5Dread(set(), serr_t(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &temp[0]);
            data.reserve(dim);
            for(const auto& e : temp) data.emplace_back(std::move(e.toError()));
            H5Treclaim(serr_t(), space(), H5P_DEFAULT, &temp[0]);
        }
    }

    template<>
    void vectorFromH5(const DSet& set, std::vector<std::pair<HostTime, HardwareQualifier>>& data) {
        Type htime_t{TypeMaker<HostTime>::makeType()};
        Type srr_t{TypeMaker<SerializableReadReq>::makeType(htime_t)};
        checkDSetType(set, srr_t);

        Space space{H5Dget_space(set())};
        hsize_t dim = H5Sget_simple_extent_ndims(space());
        if(dim != 1) throw DimensionMismatch(1, dim);
        H5Sget_simple_extent_dims(space(), &dim, nullptr);

        if(dim > 0) {
            std::vector<SerializableReadReq> temp(dim);
            H5Dread(set(), srr_t(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &temp[0]);
            data.reserve(dim);
            for(const auto& rr : temp) data.emplace_back(rr.toReadReq());
        }
    }

    template<>
    void vectorFromH5(const DSet& set, std::vector<TareReq>& data) {
        Type htime_t{TypeMaker<HostTime>::makeType()};
        Type stare_t{TypeMaker<SerializableTare>::makeType(htime_t)};
        checkDSetType(set, stare_t);

        Space space{H5Dget_space(set())};
        hsize_t dim = H5Sget_simple_extent_ndims(space());
        if(dim != 1) throw DimensionMismatch(1, dim);
        H5Sget_simple_extent_dims(space(), &dim, nullptr);

        if(dim > 0) {
            std::vector<SerializableTare> temp(dim);
            H5Dread(set(), stare_t(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &temp[0]);
            data.reserve(dim);
            for(const auto& stare : temp) data.emplace_back(stare.toTareReq());
        }
    }

    template<>
    void vectorFromH5(const DSet& set, std::vector<HostTime>& data) {
        Type htime_t{TypeMaker<HostTime>::makeType()};
        checkDSetType(set, htime_t);

        Space space{H5Dget_space(set())};
        hsize_t dim = H5Sget_simple_extent_ndims(space());
        if(dim != 1) throw DimensionMismatch(1, dim);
        H5Sget_simple_extent_dims(space(), &dim, nullptr);

        if(dim > 0) {
            data.assign(dim, 0);
            H5Dread(set(), htime_t(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &data[0]);
        }
    }

    template<>
    void vectorFromH5(const DSet& set, std::vector<CombinedTime>& data) {
        Type ctime_t{TypeMaker<CombinedTime>::makeType()};
        checkDSetType(set, ctime_t);

        Space space{H5Dget_space(set())};
        hsize_t dim = H5Sget_simple_extent_ndims(space());
        if(dim != 1) throw DimensionMismatch(1, dim);
        H5Sget_simple_extent_dims(space(), &dim, nullptr);

        if(dim > 0) {
            data.assign(dim, {});
            H5Dread(set(), ctime_t(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &data[0]);
        }
    }

    template<>
    void vectorFromH5(const DSet& set, std::vector<uint8_t>& data) {
        Type u8_t{TypeMaker<uint8_t>::makeType()};
        checkDSetType(set, u8_t);

        Space space{H5Dget_space(set())};
        hsize_t dim = H5Sget_simple_extent_ndims(space());
        if(dim != 1) throw DimensionMismatch(1, dim);
        H5Sget_simple_extent_dims(space(), &dim, nullptr);

        if(dim > 0) {
            data.assign(dim, 0);
            H5Dread(set(), u8_t(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &data[0]);
        }
    }

    template<>
    void vectorFromH5(const DSet& set, std::vector<float>& data) {
        Type float_t{TypeMaker<float>::makeType()};
        checkDSetType(set, float_t);

        Space space{H5Dget_space(set())};
        hsize_t dim = H5Sget_simple_extent_ndims(space());
        if(dim != 1) throw DimensionMismatch(1, dim);
        H5Sget_simple_extent_dims(space(), &dim, nullptr);

        if(dim > 0) {
            data.assign(dim, 0);
            H5Dread(set(), float_t(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &data[0]);
        }
    }

    template<>
    void vectorFromH5(const DSet& set, std::vector<std::string>& data) {
        Type vstr_t{TypeMaker<const char*>::makeType()};
        checkDSetType(set, vstr_t);

        Space space{H5Dget_space(set())};
        hsize_t dim = H5Sget_simple_extent_ndims(space());
        if(dim != 1) throw DimensionMismatch(1, dim);
        H5Sget_simple_extent_dims(space(), &dim, nullptr);

        if(dim > 0) {
            std::vector<const char*> temp(dim);
            H5Dread(set(), vstr_t(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &temp[0]);
            data.reserve(dim);
            for(const auto* cstr : temp) data.emplace_back(cstr);
            H5Treclaim(vstr_t(), space(), H5P_DEFAULT, &temp[0]);
        }
    }

    template<>
    void addScalarAttribute(hid_t location, const char* name, const std::string& data) {
        Space space{H5Screate(H5S_SCALAR)};
        Type vstr_t{TypeMaker<const char*>::makeType()};
        Attribute attr{H5Acreate(location, name, vstr_t(), space(), H5P_DEFAULT, H5P_DEFAULT)};
        const char* cstr = data.c_str();
        H5Awrite(attr(), vstr_t(), &cstr);
    }

    template<>
    void getScalarAttribute(hid_t location, const char* name, std::string& data) {
        Type vstr_t{TypeMaker<const char*>::makeType()};
        Attribute attr{H5Aopen(location, name, H5P_DEFAULT)};
        if(attr() < 0) throw ElementNE(name);
        const char* cstr;
        H5Aread(attr(), vstr_t(), &cstr);
        data = std::string(cstr);
        H5Treclaim(vstr_t(), H5Aget_space(attr()), H5P_DEFAULT, &cstr);
    }
} // namespace LRI::RCI::hdf
