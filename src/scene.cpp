#include "scene.h"

#include <QUuid>

SceneModel::SceneModel(QObject *parent)
    : QAbstractListModel(parent)
{
    addScene(tr("Scene 1"));
}

int SceneModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_scenes.size();
}

QVariant SceneModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_scenes.size())
        return {};
    const Scene &scene = m_scenes.at(index.row());
    switch (role) {
    case IdRole: return scene.id;
    case NameRole: return scene.name;
    case VideoSourceRole: return scene.videoSource;
    case AudioSourceRole: return scene.audioSource;
    case FiltersRole: return scene.filters;
    case LutRole: return scene.lut;
    case TransformRole: return scene.transform;
    case AITrackingModeRole: return scene.aiTrackingMode;
    default: return {};
    }
}

bool SceneModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_scenes.size())
        return false;
    Scene &scene = m_scenes[index.row()];
    switch (role) {
    case NameRole: scene.name = value.toString(); break;
    case VideoSourceRole: scene.videoSource = value.toString(); break;
    case AudioSourceRole: scene.audioSource = value.toString(); break;
    case FiltersRole: scene.filters = value.toStringList(); break;
    case LutRole: scene.lut = value.toString(); break;
    case TransformRole: scene.transform = value.toMap(); break;
    case AITrackingModeRole: scene.aiTrackingMode = value.toInt(); break;
    default: return false;
    }
    emit dataChanged(index, index, {role});
    emit sceneEdited(scene.id);
    return true;
}

QHash<int, QByteArray> SceneModel::roleNames() const
{
    return {
        {IdRole, "id"},
        {NameRole, "name"},
        {VideoSourceRole, "videoSource"},
        {AudioSourceRole, "audioSource"},
        {FiltersRole, "filters"},
        {LutRole, "lut"},
        {TransformRole, "transform"},
        {AITrackingModeRole, "aiTrackingMode"}
    };
}

Qt::ItemFlags SceneModel::flags(const QModelIndex &index) const
{
    Qt::ItemFlags flags = QAbstractListModel::flags(index);
    if (index.isValid())
        flags |= Qt::ItemIsEditable | Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled;
    return flags;
}

QString SceneModel::addScene(const QString &name)
{
    Scene scene;
    scene.id = uniqueId();
    scene.name = name.trimmed().isEmpty() ? tr("Untitled scene") : name.trimmed();
    const int row = m_scenes.size();
    beginInsertRows({}, row, row);
    m_scenes.push_back(scene);
    endInsertRows();
    emit sceneEdited(scene.id);
    return scene.id;
}

bool SceneModel::removeScene(const QString &id)
{
    if (m_scenes.size() <= 1)
        return false;
    const int row = indexOf(id);
    if (row < 0)
        return false;
    beginRemoveRows({}, row, row);
    m_scenes.removeAt(row);
    endRemoveRows();
    emit sceneEdited(id);
    return true;
}

bool SceneModel::renameScene(const QString &id, const QString &name)
{
    const int row = indexOf(id);
    if (row < 0 || name.trimmed().isEmpty())
        return false;
    return setData(index(row), name.trimmed(), NameRole);
}

bool SceneModel::moveScene(int from, int to)
{
    if (from < 0 || from >= m_scenes.size() || to < 0 || to >= m_scenes.size() || from == to)
        return false;
    pushUndo();
    const int destination = from < to ? to + 1 : to;
    beginMoveRows({}, from, from, {}, destination);
    m_scenes.move(from, to);
    endMoveRows();
    emit sceneEdited(m_scenes.at(to).id);
    return true;
}

QVariantMap SceneModel::scene(const QString &id) const
{
    const int row = indexOf(id);
    return row < 0 ? QVariantMap{} : toMap(m_scenes.at(row));
}

QString SceneModel::sceneIdAt(int row) const
{
    if (row < 0 || row >= m_scenes.size())
        return {};
    return m_scenes.at(row).id;
}

QVector<Scene> SceneModel::scenes() const
{
    return m_scenes;
}

bool SceneModel::updateScene(const Scene &scene)
{
    const int row = indexOf(scene.id);
    if (row < 0)
        return false;
    m_scenes[row] = scene;
    emit dataChanged(index(row), index(row));
    emit sceneEdited(scene.id);
    return true;
}

QJsonArray SceneModel::toJson() const
{
    QJsonArray array;
    for (const Scene &scene : m_scenes) {
        QJsonObject object;
        object["id"] = scene.id;
        object["name"] = scene.name;
        object["videoSource"] = scene.videoSource;
        object["audioSource"] = scene.audioSource;
        object["lut"] = scene.lut;
        object["aiTrackingMode"] = scene.aiTrackingMode;
        array.append(object);
    }
    return array;
}

void SceneModel::fromJson(const QJsonArray &array)
{
    beginResetModel();
    m_scenes.clear();
    for (const QJsonValue &value : array) {
        const QJsonObject object = value.toObject();
        Scene scene;
        scene.id = object.value("id").toString(uniqueId());
        scene.name = object.value("name").toString(tr("Scene"));
        scene.videoSource = object.value("videoSource").toString();
        scene.audioSource = object.value("audioSource").toString();
        scene.lut = object.value("lut").toString();
        scene.aiTrackingMode = object.value("aiTrackingMode").toInt();
        m_scenes.push_back(scene);
    }
    if (m_scenes.isEmpty()) {
        Scene scene;
        scene.id = uniqueId();
        scene.name = tr("Scene 1");
        m_scenes.push_back(scene);
    }
    endResetModel();
}


bool SceneModel::canUndo() const { return !m_undoStack.isEmpty(); }

bool SceneModel::canRedo() const { return !m_redoStack.isEmpty(); }

void SceneModel::pushUndo()
{
    m_undoStack.push_back(m_scenes);
    if (m_undoStack.size() > 50)
        m_undoStack.removeFirst();
    m_redoStack.clear();
    emit undoRedoChanged();
}

bool SceneModel::undo()
{
    if (m_undoStack.isEmpty())
        return false;
    m_redoStack.push_back(m_scenes);
    m_scenes = m_undoStack.takeLast();
    emit dataChanged(index(0), index(m_scenes.size() - 1));
    emit undoRedoChanged();
    emit sceneEdited(m_scenes.first().id);
    return true;
}

bool SceneModel::redo()
{
    if (m_redoStack.isEmpty())
        return false;
    m_undoStack.push_back(m_scenes);
    m_scenes = m_redoStack.takeLast();
    emit dataChanged(index(0), index(m_scenes.size() - 1));
    emit undoRedoChanged();
    emit sceneEdited(m_scenes.first().id);
    return true;
}

QString SceneModel::uniqueId() const
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

int SceneModel::indexOf(const QString &id) const
{
    for (int i = 0; i < m_scenes.size(); ++i) {
        if (m_scenes.at(i).id == id)
            return i;
    }
    return -1;
}

QVariantMap SceneModel::toMap(const Scene &scene)
{
    return {
        {"id", scene.id},
        {"name", scene.name},
        {"videoSource", scene.videoSource},
        {"audioSource", scene.audioSource},
        {"filters", scene.filters},
        {"lut", scene.lut},
        {"transform", scene.transform},
        {"aiTrackingMode", scene.aiTrackingMode}
    };
}
