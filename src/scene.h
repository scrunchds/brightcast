#pragma once

#include <QAbstractListModel>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QVector>

struct Scene
{
    QString id;
    QString name;
    QString videoSource;
    QString audioSource;
    QStringList filters;
    QString lut;
    QVariantMap transform;
    int aiTrackingMode = 0;
};

class SceneModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        NameRole,
        VideoSourceRole,
        AudioSourceRole,
        FiltersRole,
        LutRole,
        TransformRole,
        AITrackingModeRole
    };
    Q_ENUM(Roles)

    explicit SceneModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
    QHash<int, QByteArray> roleNames() const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

    Q_INVOKABLE QString addScene(const QString &name);
    Q_INVOKABLE bool removeScene(const QString &id);
    Q_INVOKABLE bool renameScene(const QString &id, const QString &name);
    Q_INVOKABLE bool moveScene(int from, int to);
    Q_INVOKABLE QVariantMap scene(const QString &id) const;
    Q_INVOKABLE QString sceneIdAt(int row) const;
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();
    Q_INVOKABLE bool canUndo() const;
    Q_INVOKABLE bool canRedo() const;

    QVector<Scene> scenes() const;
    bool updateScene(const Scene &scene);
    QJsonArray toJson() const;
    void fromJson(const QJsonArray &array);

signals:
    void sceneEdited(const QString &id);
    void undoRedoChanged();

private:
    void pushUndo();
    QString uniqueId() const;
    int indexOf(const QString &id) const;
    static QVariantMap toMap(const Scene &scene);
    QVector<Scene> m_scenes;
    QVector<QVector<Scene>> m_undoStack;
    QVector<QVector<Scene>> m_redoStack;
};
