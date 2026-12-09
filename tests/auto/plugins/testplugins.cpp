// SPDX-License-Identifier: GPL-3.0-or-later

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
*
* Copyright (C) 2013 - 2024, nymea GmbH
* Copyright (C) 2024 - 2025, chargebyte austria GmbH
*
* This file is part of nymea.
*
* nymea is free software: you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation, either version 3 of the License, or
* (at your option) any later version.
*
* nymea is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
* GNU General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with nymea. If not, see <https://www.gnu.org/licenses/>.
*
* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "nymeatestbase.h"
#include "integrations/pluginmetadata.h"
#include "integrations/thingutils.h"
#include "jsonrpc/jsonhandler.h"
#include <QJsonArray>
#include <QJsonDocument>

using namespace nymeaserver;

class ParamTypeJsonHandler : public JsonHandler
{
public:
    ParamTypeJsonHandler()
    {
        registerEnum<Types::Unit>();
        registerEnum<Types::InputType>();
        registerObject<ParamType, ParamTypes>();
    }

    QString name() const override { return "ParamTypeTest"; }
};

class TestPlugins: public NymeaTestBase
{
    Q_OBJECT

private slots:
    void optionalAccessInterfaces()
    {
        const Interface charger = ThingUtils::loadInterface("evcharger");
        QVERIFY(charger.isValid());
        bool foundMode = false;
        foreach (const InterfaceStateType &state, charger.stateTypes()) {
            if (state.name() == "accessMode") {
                foundMode = true;
                QVERIFY(state.optional());
                QCOMPARE(state.type(), QMetaType::QString);
            }
        }
        QVERIFY(foundMode);
        bool foundModeAction = false;
        foreach (const InterfaceActionType &action, charger.actionTypes()) {
            if (action.name() == "accessMode") {
                foundModeAction = true;
                // Fixed implementations may omit the action even when exposing the state.
                QVERIFY(action.optional());
            }
        }
        QVERIFY(foundModeAction);

        const Interface reader = ThingUtils::loadInterface("rfid");
        QVERIFY(reader.isValid());
        bool foundAvailability = false;
        foreach (const InterfaceStateType &state, reader.stateTypes()) {
            if (state.name() == "rfidEnrollmentAvailable") {
                foundAvailability = true;
                QVERIFY(state.optional());
                QCOMPARE(state.type(), QMetaType::Bool);
            }
        }
        QVERIFY(foundAvailability);
        foreach (const InterfaceActionType &action, reader.actionTypes())
            QVERIFY(action.name() != "rfidEnrollmentAvailable");
    }

    void settingStateAssociation_data()
    {
        QTest::addColumn<QString>("placement");
        QTest::addColumn<QString>("target");
        QTest::addColumn<bool>("writable");
        QTest::addColumn<bool>("valid");
        const QString target = "{00000000-0000-0000-0000-000000000005}";
        QTest::newRow("legacy") << "settingsTypes" << QString() << true << true;
        QTest::newRow("associated") << "settingsTypes" << target << true << true;
        QTest::newRow("missing-state") << "settingsTypes" << "{00000000-0000-0000-0000-000000000099}" << true << false;
        QTest::newRow("read-only-state") << "settingsTypes" << target << false << false;
        QTest::newRow("null-uuid") << "settingsTypes" << "{00000000-0000-0000-0000-000000000000}" << true << false;
        QTest::newRow("cross-class") << "otherClass" << target << true << false;
        QTest::newRow("plugin-parameter") << "plugin" << target << true << false;
        QTest::newRow("action-parameter") << "actionTypes" << target << true << false;
        QTest::newRow("event-parameter") << "eventTypes" << target << true << false;
        QTest::newRow("browser-action-parameter") << "browserItemActionTypes" << target << true << false;
        QTest::newRow("invalid-uuid") << "settingsTypes" << "invalid" << true << false;
        QTest::newRow("thing-parameter") << "paramTypes" << target << true << false;
        QTest::newRow("discovery-parameter") << "discoveryParamTypes" << target << true << false;
    }

    void settingStateAssociation()
    {
        QFETCH(QString, placement);
        QFETCH(QString, target);
        QFETCH(bool, writable);
        QFETCH(bool, valid);
        QJsonObject root = QJsonDocument::fromJson(R"({
            "id":"00000000-0000-0000-0000-000000000001", "name":"test", "displayName":"Test",
            "vendors":[{"id":"00000000-0000-0000-0000-000000000002", "name":"test", "displayName":"Test",
                "thingClasses":[{"id":"00000000-0000-0000-0000-000000000003", "name":"charger", "displayName":"Charger"}]}]
        })").object();
        QJsonObject vendor = root.value("vendors").toArray().first().toObject();
        QJsonObject thingClass = vendor.value("thingClasses").toArray().first().toObject();
        QJsonObject setting{{"id", "00000000-0000-0000-0000-000000000004"},
                            {"name", "mode"}, {"displayName", "Mode"}, {"type", "QString"},
                            {"defaultValue", "0 | Disabled"}};
        if (!target.isEmpty())
            setting.insert("stateTypeId", target);
        if (placement == "plugin") {
            root.insert("paramTypes", QJsonArray{setting});
        } else if (placement == "actionTypes" || placement == "eventTypes" || placement == "browserItemActionTypes") {
            thingClass.insert(placement, QJsonArray{QJsonObject{
                {"id", "00000000-0000-0000-0000-000000000006"}, {"name", "test"},
                {"displayName", "Test"}, {"paramTypes", QJsonArray{setting}}}});
        } else {
            thingClass.insert(placement == "otherClass" ? "settingsTypes" : placement, QJsonArray{setting});
        }
        thingClass.insert("stateTypes", QJsonArray{QJsonObject{
            {"id", "00000000-0000-0000-0000-000000000005"}, {"name", "accessMode"},
            {"displayName", "Access mode"}, {"type", "QString"}, {"defaultValue", "free"},
            {"writable", writable}, {"displayNameAction", "Set access mode"}}});
        QJsonArray thingClasses;
        if (placement == "otherClass") {
            QJsonObject otherClass{{"id", "00000000-0000-0000-0000-000000000007"},
                                   {"name", "other"}, {"displayName", "Other"},
                                   {"stateTypes", thingClass.take("stateTypes")}};
            thingClasses.append(otherClass);
        }
        thingClasses.append(thingClass);
        vendor.insert("thingClasses", thingClasses);
        root.insert("vendors", QJsonArray{vendor});
        const PluginMetadata metadata(root);
        QVERIFY2(metadata.isValid() == valid, qPrintable(metadata.validationErrors().join("\n")));
        if (!valid) {
            const QString errors = metadata.validationErrors().join("\n");
            QVERIFY2(errors.contains("stateTypeId association") || errors.contains("must reference a writable state in the same Thing class"), qPrintable(errors));
        }
        if (valid) {
            const ParamType settingType = metadata.thingClasses().first().settingsTypes().first();
            QCOMPARE(settingType.stateTypeId(), QUuid(target));
            // Exercise the same generic registration and packing used by IntegrationsHandler.
            const ParamTypeJsonHandler handler;
            QCOMPARE(handler.jsonObjects().value("ParamType").toMap().value("o:stateTypeId").toString(), QString("Uuid"));
            const QVariantMap packed = handler.pack(settingType).toMap();
            QCOMPARE(packed.contains("stateTypeId"), !target.isEmpty());
            const QJsonObject wire = QJsonDocument::fromJson(QJsonDocument::fromVariant(packed).toJson()).object();
            QCOMPARE(QUuid(wire.value("stateTypeId").toString()), QUuid(target));
            QCOMPARE(handler.unpack<ParamType>(wire.toVariantMap()).stateTypeId(), QUuid(target));
            // The association does not convert the stored setting into the state's enum.
            QCOMPARE(settingType.defaultValue().toString(), QString("0 | Disabled"));
        }
    }

};

#include "testplugins.moc"
QTEST_MAIN(TestPlugins)
