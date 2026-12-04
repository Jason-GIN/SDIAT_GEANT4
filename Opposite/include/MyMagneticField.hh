#ifndef myMAGFIELD_HH
#define myMAGFIELD_HH

#include "G4MagneticField.hh"
#include "G4ThreeVector.hh"
#include "G4SystemOfUnits.hh"
#include "IGRF14.hh"

enum class FieldType : uint8_t {
    kNone = 0, kUniform = 1, kDipole = 2, kGlobalDipole = 3, kIGRF = 4
};

class MyMagneticField : public G4MagneticField
{
  public:  // with description

    MyMagneticField();

    //MyMagneticField(G4bool FieldEnabled,
    //                G4String FieldType,
    //                G4ThreeVector Geolocation,
    //                G4ThreeVector UniStrength);

    virtual ~MyMagneticField() override;

    void GetFieldValue(const G4double Track[7], G4double B[3]) const;
    void EnableField(G4bool enable){fFieldEnabled = enable;};
    //void SetFieldType(G4String type){fFieldType = type;};
    void SetDipoleFieldParameters(G4ThreeVector geo){fGeolocation = geo;};
    void SetUniformFieldParameters(G4ThreeVector stre){fUniStrength = stre;};
    void SetFieldType(G4String type) {
        if (type == "uniform") fFieldTypeEnum = FieldType::kUniform;
        else if (type == "dipole") fFieldTypeEnum = FieldType::kDipole;
        else if (type == "globaldipole") fFieldTypeEnum = FieldType::kGlobalDipole;
        else if (type == "igrf") fFieldTypeEnum = FieldType::kIGRF;
        fFieldType = type;  // 保留字符串以便查询
    }

    // IGRF14 磁场的纪元（十进制年），默认 2025.0（与 Python 追踪层一致）
    void SetIGRFDate(G4double date){fIGRFDate = date;};
    G4double GetIGRFDate() const {return fIGRFDate;};

    // IGRF14 球谐截断阶数（1..13），默认 13 = 完整 IGRF-14（逐位精确）。
    // < 13 会丢弃高阶多极子，以可控物理误差换取速度（见 igrf_test/sweep.cc）。
    void SetIGRFDegree(G4int nmx){fIGRFDegree = nmx; fIGRFEval.setMaxDegree(nmx);};
    G4int GetIGRFDegree() const {return fIGRFDegree;};

    G4ThreeVector GetDipoleFieldParameters() const {return fGeolocation;};
    G4ThreeVector GetUniformFieldParameters() const {return fUniStrength;};
    G4bool IsFieldEnabled() const {return fFieldEnabled;};
    G4String GetFieldType() const {return fFieldType;};

    MyMagneticField* Clone() const override;
    //G4Field* Clone() const;

  private:
    G4ThreeVector  fGeolocation = {0.0, 0.0, 0.0};   //{r, lat,lon};
    G4ThreeVector  fUniStrength = {0.0, 0.0, 0.0};  //{Bx, By , Bz} in Gauss;
    G4String fFieldType = "uniform";
    G4bool fFieldEnabled = false;
    FieldType fFieldTypeEnum = FieldType::kNone;  // 替换 G4String fFieldType
    G4double fIGRFDate = 2025.0;                  // IGRF14 纪元（十进制年）
    G4int fIGRFDegree = 13;                       // IGRF14 截断阶数（默认完整）
    IGRF14Eval fIGRFEval;                         // 优化版 IGRF14 求值器（预计算表）


    void DipoleField(const G4double Track[7], G4double B[3]) const;
    void GlogalDipoleField(const G4double Track[7], G4double B[3]) const;
    void UniformField(const G4double Track[7], G4double B[3]) const;
    void IGRFField(const G4double Track[7], G4double B[3]) const;

};



#endif