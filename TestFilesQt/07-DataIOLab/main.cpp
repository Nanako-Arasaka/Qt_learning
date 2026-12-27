#include <QCoreApplication>      // 控制台应用对象，管理应用名/组织名等全局信息
#include <QFile>                 // 文件读写
#include <QDir>                  // 目录创建、路径拼接、目录遍历
#include <QFileInfo>             // 文件元信息（是否存在、大小、文件名等）
#include <QTextStream>           // 文本流读写，内部有缓冲，注意 flush
#include <QDataStream>           // 二进制流读写，注意版本一致
#include <QJsonDocument>         // JSON 文档根对象
#include <QJsonObject>           // JSON 对象
#include <QJsonArray>            // JSON 数组
#include <QJsonValue>            // JSON 值
#include <QJsonParseError>       // JSON 解析错误信息
#include <QSettings>             // 用户偏好/配置持久化
#include <QStandardPaths>        // 标准可写目录定位
#include <QRegularExpression>    // 正则表达式
#include <QDebug>                // qDebug / qWarning 控制台输出
#include <QDateTime>             // 当前时间
#include <QString>               // 字符串
#include <QStringList>           // 字符串列表
#include <QByteArray>            // 字节数组
#include <QVariant>              // QSettings 值容器
#include <QSize>                 // QSize，用于演示保存窗口尺寸

// ============================================================
// DataIOLab 的程序入口：文本与二进制存储、JSON 序列化、QSettings 与正则匹配演示
// ============================================================

// ============================================================
// 简单任务结构：用于 JSON 与 QDataStream 演示
// ============================================================
struct Task {
    int id = 0;         // 任务编号
    QString title;      // 任务标题
    bool done = false;  // 是否完成
};

// ============================================================
// 自定义二进制流读写操作符
//
// 注意：
// 1. operator<< 与 operator>> 必须成对实现，写入顺序与读取顺序完全一致；
// 2. QDataStream 对 QString、容器等类型的序列化格式依赖版本，
//    读写双方必须调用相同的 setVersion()；
// 3. 返回流引用以支持链式调用。
// ============================================================
QDataStream &operator<<(QDataStream &out, const Task &t) {
    out << t.id << t.title << t.done;
    return out;
}

QDataStream &operator>>(QDataStream &in, Task &t) {
    in >> t.id >> t.title >> t.done;
    return in;
}

int main(int argc, char *argv[]) {
    // 创建 QCoreApplication：
    // 控制台 Qt 程序用它初始化 Qt 环境；
    // 本实验不启动事件循环，因为它只做同步文件/数据操作。
    QCoreApplication app(argc, argv);

    // ------------------------------------------------------------
    // 1. 设置组织名/应用名
    // QSettings 和 QStandardPaths::AppDataLocation 都依赖它们定位存储位置。
    // 必须在获取数据目录和创建 QSettings 之前设置。
    // ------------------------------------------------------------
    QCoreApplication::setOrganizationName("QtLearn");
    QCoreApplication::setApplicationName("DataIOLab");

    // ------------------------------------------------------------
    // 2. 获取可写的应用数据目录
    // 使用 QStandardPaths 而不是硬编码盘符，保证跨平台可移植。
    // AppDataLocation 在 Windows 通常位于 AppData 下，
    // Linux/macOS 位于用户配置/数据目录下。
    // ------------------------------------------------------------
    const QString dataDir = QStandardPaths::writableLocation(
        QStandardPaths::AppDataLocation);

    // 当前工作目录（CWD）：
    // const QString dataDir = QDir::currentPath();
    // const QString dataDir = QDir::currentPath() + "/data";

    // 目录不存在则递归创建；这里不检查返回值，
    // 若创建失败，后续打开文件会给出明确错误。
    QDir().mkpath(dataDir);

    // 用 QDir::filePath 拼接路径，避免手工拼 "/" 带来的跨平台细节问题。
    const QDir dir(dataDir);
    const QString jsonPath = dir.filePath("tasks.json");
    const QString binPath  = dir.filePath("tasks.bin");
    const QString txtPath  = dir.filePath("log.txt");

    qDebug() << "数据目录:" << dataDir;

    // ------------------------------------------------------------
    // 3. JSON 序列化写入
    // 构造一个包含两个任务对象的 JSON 数组，并以缩进格式写入文件。
    // ------------------------------------------------------------
    QJsonArray arr;
    {
        QJsonObject o1;
        o1["id"] = 1;
        o1["title"] = "学习 QFile 与 JSON";
        o1["done"] = false;
        arr.append(o1);

        QJsonObject o2;
        o2["id"] = 2;
        o2["title"] = "学习 QSettings";
        o2["done"] = true;
        arr.append(o2);
    }

    {
        QFile f(jsonPath);

        // 写文件必须检查 open 是否成功，并输出 errorString() 便于定位。
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            qWarning() << "打开 JSON 写入失败:" << f.errorString();
            return 1;
        }

        const QJsonDocument doc(arr);

        // Indented：带缩进格式，便于人工阅读；
        // 若追求紧凑可改用 QJsonDocument::Compact。
        f.write(doc.toJson(QJsonDocument::Indented));

        // 显式关闭：释放文件句柄，确保数据落盘。
        f.close();
    }

    // ------------------------------------------------------------
    // 4. JSON 读取并解析
    // 重点：检查打开失败、解析错误、顶层类型是否符合预期。
    // ------------------------------------------------------------
    {
        QFile f(jsonPath);

        if (!f.open(QIODevice::ReadOnly)) {
            qWarning() << "打开 JSON 读取失败:" << f.errorString();
            return 1;
        }

        const QByteArray bytes = f.readAll();
        f.close();

        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(bytes, &err);

        if (err.error != QJsonParseError::NoError) {
            qWarning() << "JSON 解析失败:" << err.errorString();
            return 1;
        }

        if (!doc.isArray()) {
            qWarning() << "JSON 顶层不是数组";
            return 1;
        }

        const QJsonArray readArr = doc.array();
        for (const QJsonValue &v : readArr) {
            const QJsonObject o = v.toObject();

            // 用 value() 读取字段，语义更清晰：
            // 缺失键会得到 Undefined，转 toInt()/toString()/toBool() 时使用默认值。
            qDebug() << "JSON 任务:"
                     << o.value("id").toInt()
                     << o.value("title").toString()
                     << o.value("done").toBool();
        }
    }

    // ------------------------------------------------------------
    // 5. QDataStream 二进制写入与读出
    //
    // 关键点：
    // - 写入方和读取方必须设置相同版本；
    // - 自定义类型通过成对的 operator<< / operator>> 读写；
    // - 读取循环用 atEnd() 判断结束，并检查 status() 是否 Ok。
    // ------------------------------------------------------------
    {
        QFile f(binPath);

        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            qWarning() << "打开二进制写入失败:" << f.errorString();
            return 1;
        }

        QDataStream out(&f);
        out.setVersion(QDataStream::Qt_6_5); // 写入方版本

        out << Task{1, "二进制任务A", false}
            << Task{2, "二进制任务B", true};

        f.close();
    }

    {
        QFile f(binPath);

        if (!f.open(QIODevice::ReadOnly)) {
            qWarning() << "打开二进制读取失败:" << f.errorString();
            return 1;
        }

        QDataStream in(&f);
        in.setVersion(QDataStream::Qt_6_5); // 必须与写入方一致

        Task t;
        while (!in.atEnd()) {
            in >> t;

            if (in.status() != QDataStream::Ok) {
                qWarning() << "二进制读取出错";
                break;
            }

            qDebug() << "二进制任务:" << t.id << t.title << t.done;
        }

        f.close();
    }

    // ------------------------------------------------------------
    // 6. QTextStream 写文本日志
    //
    // 注意：
    // QTextStream 有内部缓冲，必须在关闭 QFile 前 flush，
    // 或者让 QTextStream 先析构，否则可能丢数据或触发设备已关闭告警。
    // Qt 6 默认使用 UTF-8 编码。
    // ------------------------------------------------------------
    {
        QFile f(txtPath);

        if (!f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
            qWarning() << "打开文本日志写入失败:" << f.errorString();
            return 1;
        }

        {
            QTextStream ts(&f);
            ts << "运行时间: "
               << QDateTime::currentDateTime().toString(Qt::ISODate) << "\n";
            ts << "任务数量: 2\n";

            // 显式刷新缓冲区，确保内容写入 QFile。
            ts.flush();
        } // ts 先析构，释放对 QFile 的依赖

        f.close();
    }

    // ------------------------------------------------------------
    // 7. QSettings 保存与读取用户偏好/窗口状态
    //
    // 默认构造函数使用前面设置的组织名/应用名：
    // - Windows：写入注册表；
    // - Linux/macOS：写入用户配置文件。
    // QSettings 支持 QSize 等 Qt 类型。
    // ------------------------------------------------------------
    {
        QSettings settings;

        settings.setValue("window/size", QSize(800, 600));
        settings.setValue("last/dir", dataDir);
        settings.setValue("prefs/autoSave", true);

        // 显式 sync 确保立即落盘；通常析构时也会自动同步。
        settings.sync();

        const QSize sz = settings.value("window/size").toSize();
        const QString lastDir = settings.value("last/dir").toString();
        const bool autoSave = settings.value("prefs/autoSave", false).toBool();

        qDebug() << "QSettings:" << sz << lastDir << autoSave;
    }

    // ------------------------------------------------------------
    // 8. QRegularExpression 校验与匹配
    // ------------------------------------------------------------
    {
        // 简单邮箱正则：
        // 用户名部分允许字母、数字和 ._%+-；
        // 域名部分允许字母数字和 .-；
        // 顶级域名至少 2 个字母。
        const QRegularExpression emailRe(
            R"(^[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}$)");

        const QStringList tests = {
            "user@example.com",
            "bad-email",
            "qt_dev@qt.io"
        };

        for (const QString &s : tests) {
            const QRegularExpressionMatch m = emailRe.match(s);
            qDebug() << s << "是邮箱?" << m.hasMatch();
        }

        // 在文本中查找所有连续数字。
        const QRegularExpression numRe(R"(\d+)");
        const QString text = "版本 6.5，端口 8080，重试 3 次";

        auto it = numRe.globalMatch(text);
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            qDebug() << "匹配数字:" << m.captured(0);
        }
    }

    // ------------------------------------------------------------
    // 9. 文件信息与目录遍历
    // ------------------------------------------------------------
    {
        const QFileInfo info(jsonPath);

        qDebug() << "文件是否存在:" << info.exists()
                 << "大小:" << info.size()
                 << "文件名:" << info.fileName();

        // 只列出普通文件，不包含目录。
        const QStringList files = dir.entryList(QDir::Files);
        qDebug() << "目录文件列表:" << files;
    }

    // 控制台实验不需要事件循环，直接返回 0。
    return 0;
}