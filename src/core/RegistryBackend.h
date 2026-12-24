#pragma once

#include "BrowserModels.h"

#include <QString>

class IRegistryBackend {
public:
    virtual ~IRegistryBackend() = default;

    virtual bool readDefaultUrlProgId(const QString &protocol,
                                      QString *outProgId,
                                      QString *outSource,
                                      QString *outError) const = 0;

    virtual QString readEffectiveCommand(const QString &progId) const = 0;
    virtual QString readHklmCommand(const QString &progId) const = 0;
    virtual bool readDelegateExecute(const QString &progId, QString *outValue) const = 0;

    virtual RegistryValueInfo readHkcuDefaultValue(const QString &relativeKey) const = 0;
    virtual bool hkcuKeyExists(const QString &relativeKey) const = 0;

    virtual bool setHkcuDefaultValue(const QString &relativeKey,
                                     const QString &value,
                                     const QString &kind,
                                     QString *outError) = 0;
    virtual bool deleteHkcuDefaultValue(const QString &relativeKey, QString *outError) = 0;
    virtual bool deleteHkcuKeyIfEmpty(const QString &relativeKey, QString *outError) = 0;

    virtual void notifyAssociationChanged() = 0;
};

class WinRegistryBackend : public IRegistryBackend {
public:
    bool readDefaultUrlProgId(const QString &protocol,
                              QString *outProgId,
                              QString *outSource,
                              QString *outError) const override;

    QString readEffectiveCommand(const QString &progId) const override;
    QString readHklmCommand(const QString &progId) const override;
    bool readDelegateExecute(const QString &progId, QString *outValue) const override;

    RegistryValueInfo readHkcuDefaultValue(const QString &relativeKey) const override;
    bool hkcuKeyExists(const QString &relativeKey) const override;

    bool setHkcuDefaultValue(const QString &relativeKey,
                             const QString &value,
                             const QString &kind,
                             QString *outError) override;
    bool deleteHkcuDefaultValue(const QString &relativeKey, QString *outError) override;
    bool deleteHkcuKeyIfEmpty(const QString &relativeKey, QString *outError) override;

    void notifyAssociationChanged() override;
};
