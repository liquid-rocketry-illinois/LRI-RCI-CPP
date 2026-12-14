#include "data/hdf_utils.h"

namespace LRI::RCI::hdf {
    void checkDSetType(const DSet& dset, const Type& type) {
        hid_t dtype = H5Dget_type(dset());
        if(!H5Tequal(dtype, type())) throw std::runtime_error(std::format("Type mismatch"));
    }

    std::vector<const char*> cstrVector(const std::vector<std::string>& v) {
        std::vector<const char*> csv;
        csv.reserve(v.size());
        for(const auto& str : v) csv.push_back(str.c_str());
        return csv;
    }

    void strIntoH5(hid_t dest, const char* name, const std::string& str, const Type& vstr) {
        hsize_t dims[1] = {1};
        Space space{H5Screate_simple(1, dims, nullptr)};
        DSet dset{H5Dcreate(dest, name, vstr(), space(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT)};
        const char* strptr = str.c_str();
        H5Dwrite(dset(), vstr(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &strptr);
    }

    void strFromH5(const DSet& dset, std::string& str, const Type& vstr) {
        Space space{H5Dget_space(dset())};
        hsize_t dim = H5Sget_simple_extent_ndims(space());
        if(dim != 1) throw std::runtime_error("dim");
        H5Sget_simple_extent_dims(space(), &dim, nullptr);
        if(dim != 1) throw std::runtime_error("dim");
        char* rstr;
        H5Dread(dset(), vstr(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &rstr);
        str = std::string(rstr, strlen(rstr));
        H5Treclaim(vstr(), space(), H5P_DEFAULT, &rstr);
    }

    void strFromH5(hid_t location, const char* name, std::string& str, const Type& vstr) {
        DSet dset{H5Dopen(location, name, H5P_DEFAULT)};
        strFromH5(dset, str, vstr);
    }

    // String vectors need a specialization. They must be called with type=vstring type
    template<>
    void vectorFromH5<std::string>(hid_t location, const char* name, std::vector<std::string>& data, const Type& type) {
        DSet dset{H5Dopen(location, name, H5P_DEFAULT)};
        if(dset() < 0) throw std::runtime_error(std::format("Cant open dset {}", name));
        checkDSetType(dset, type);
        Space space{H5Dget_space(dset())};
        hsize_t dim = H5Sget_simple_extent_ndims(space());
        if(dim != 1) throw std::runtime_error("dim error vectorFromH5<std::string>");
        H5Sget_simple_extent_dims(space(), &dim, nullptr);
        data.reserve(dim);
        if(dim > 0) {
            std::vector<const char*> cstrv;
            cstrv.assign(dim, nullptr);
            H5Dread(dset(), type(), H5S_ALL, H5S_ALL, H5P_DEFAULT, &cstrv[0]);
            for(const auto& cs : cstrv) data.emplace_back(cs);
            H5Treclaim(type(), space(), H5P_DEFAULT, &cstrv[0]);
        }
    }

    template<>
    void addScalarAttribute(hid_t location, const char* name, const std::string& data, const Type& type) {
        Space space{H5Screate(H5S_SCALAR)};
        Attribute attr{H5Acreate(location, name, type(), space(), H5P_DEFAULT, H5P_DEFAULT)};
        const char* cstr = data.c_str();
        H5Awrite(attr(), type(), &cstr);
    }

    template<>
    void getScalarAttribute(hid_t location, const char* name, std::string& data, const Type& type) {
        Attribute attr{H5Aopen(location, name, H5P_DEFAULT)};
        const char* cstr;
        H5Aread(attr(), type(), &cstr);
        data = std::string(cstr);
        H5Treclaim(type(), H5Aget_space(attr()), H5P_DEFAULT, &cstr);
    }
} // namespace LRI::RCI::hdf
