#include <QApplication>                 // 应用程序对象，负责启动主事件循环
#include <QWidget>                      // 基础窗口控件
#include <QVBoxLayout>                  // 垂直布局
#include <QHBoxLayout>                  // 水平布局
#include <QPushButton>                  // 按钮控件
#include <QTextEdit>                    // 多行文本编辑框，这里用作只读输出
#include <QLabel>                       // 单行标签，这里用作状态提示
#include <QNetworkAccessManager>        // 网络请求管理器
#include <QNetworkRequest>              // 网络请求对象
#include <QNetworkReply>                // 网络响应对象
#include <QJsonDocument>                // JSON 文档根对象
#include <QJsonObject>                  // JSON 对象
#include <QJsonArray>                   // JSON 数组
#include <QJsonValue>                   // JSON 值
#include <QJsonParseError>              // JSON 解析错误信息
#include <QUrl>                         // URL
#include <QString>                      // 字符串
#include <QByteArray>                   // 字节数组
#include <QDebug>                       // qDebug / qWarning 输出

// ============================================================
// NetworkLab-01 的程序入口：界面异步 JSON 请求与离线模拟数据解析演示
// ============================================================

// ============================================================
// 主窗口：演示在线 JSON 请求与离线模拟 JSON 解析
//
// 说明：
// 本类没有自定义信号与槽，只连接 QPushButton::clicked 和 QNetworkReply::finished，
// 并使用带 context 的 Lambda，因此不需要 Q_OBJECT 和 moc 生成代码。
// 若后续需要声明自定义信号与槽或使用 qobject_cast<NetworkWindow*>，
// 请将类拆到 networkwindow.h，并加回 Q_OBJECT，同时把头文件加入 CMake 目标。
// ============================================================
class NetworkWindow : public QWidget {
public:
    explicit NetworkWindow(QWidget *parent = nullptr) : QWidget(parent) {
        setWindowTitle("Network Lab");

        // 根布局：上方工具条 + 下方输出框。
        auto *root = new QVBoxLayout(this);
        auto *top = new QHBoxLayout;

        // 创建控件，全部以 this 为 parent，由窗口对象树管理。
        auto *fetchBtn = new QPushButton("在线请求 JSON", this);
        auto *mockBtn  = new QPushButton("离线模拟数据", this);
        auto *status   = new QLabel("就绪", this);
        auto *output   = new QTextEdit(this);
        output->setReadOnly(true); // 只读输出框

        top->addWidget(fetchBtn);
        top->addWidget(mockBtn);
        top->addWidget(status, 1); // stretch=1，让状态标签占据剩余宽度
        root->addLayout(top);
        root->addWidget(output);

        // 先初始化成员指针，再连接信号，避免回调访问未初始化成员。
        m_manager  = new QNetworkAccessManager(this);
        m_fetchBtn = fetchBtn;
        m_status   = status;
        m_output   = output;

        // 在线请求：
        // 请求开始后禁用按钮，避免用户连续点击堆积多个请求。
        // context 传 this：窗口销毁时连接自动断开，避免悬空调用。
        connect(fetchBtn, &QPushButton::clicked, this,
                [this]() {
                    if (m_fetchBtn) {
                        m_fetchBtn->setEnabled(false);
                    }
                    if (m_status) {
                        m_status->setText("请求中...");
                    }
                    startRequest();
                });

        // 离线模拟：
        // 不依赖网络，直接构造一段 JSON 字节数组并复用解析逻辑，
        // 方便在无网络、证书/SSL 环境不完整时练习 JSON 解析与界面刷新。
        connect(mockBtn, &QPushButton::clicked, this,
                [this]() {
                    const QByteArray mock = R"([
                        {"id": 1, "title": "离线任务 A", "completed": false},
                        {"id": 2, "title": "离线任务 B", "completed": true}
                    ])";
                    parseAndShow(mock, m_output, m_status);
                });
    }

private:
    // 发起在线 GET 请求
    void startRequest() {
        if (!m_manager) {
            return;
        }

        // 使用公开占位 JSON 接口；返回顶层 JSON 数组。
        QNetworkRequest req(QUrl("https://jsonplaceholder.typicode.com/todos"));

        // GET 请求通常没有请求体，这里设置 Accept 头表示期望 JSON 响应；
        // 相比设置 Content-Type 更符合语义。
        req.setRawHeader("Accept", "application/json");

        // 设置 5 秒传输超时（Qt 5.15+ / Qt 6 可用），避免无限等待。
        req.setTransferTimeout(5000);

        QNetworkReply *reply = m_manager->get(req);

        // 只连接 finished 即可统一处理成功与失败。
        // context 传 this：窗口销毁时连接自动断开。
        // reply 的 parent 是 QNetworkAccessManager，m_manager 的 parent 是 this，
        // 所以窗口销毁时 reply 也会随对象树安全销毁。
        connect(reply, &QNetworkReply::finished, this,
                [this, reply]() {
                    // 无论成功失败，先恢复按钮可用。
                    if (m_fetchBtn) {
                        m_fetchBtn->setEnabled(true);
                    }

                    // 读取响应体；即使出错也可读取用于调试。
                    const QByteArray data = reply->readAll();

                    if (reply->error() != QNetworkReply::NoError) {
                        // 常见失败：断网、域名解析失败、超时、
                        // Windows 缺少 OpenSSL DLL 导致 TLS 初始化失败等。
                        const QString errText = reply->errorString();

                        if (m_status) {
                            m_status->setText(QString("请求失败：%1").arg(errText));
                        }
                        qWarning() << "Network error:" << errText;
                    } else {
                        // 成功：解析 JSON 并刷新输出框和状态。
                        parseAndShow(data, m_output, m_status);
                    }

                    // 关键：Reply 必须回收，否则泄漏；
                    // 使用 deleteLater 避免在信号回调中途直接 delete。
                    reply->deleteLater();
                });
    }

    // 解析 JSON 并显示到输出框。
    static void parseAndShow(const QByteArray &data,
                             QTextEdit *output,
                             QLabel *status) {
        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(data, &err);

        if (err.error != QJsonParseError::NoError) {
            if (status) {
                status->setText("JSON 解析失败：" + err.errorString());
            }
            return;
        }

        // 兼容顶层是数组或对象的简单情况：
        // - 在线接口 jsonplaceholder 返回数组；
        // - 离线 mock 也是数组；
        // - 若顶层是单个对象，则包装成单元素数组处理。
        QJsonArray arr;
        if (doc.isArray()) {
            arr = doc.array();
        } else if (doc.isObject()) {
            arr.append(doc.object());
        } else {
            if (status) {
                status->setText("JSON 顶层类型不支持（既非数组也非对象）");
            }
            return;
        }

        QString text;
        int count = 0;

        for (const QJsonValue &v : arr) {
            if (!v.isObject()) {
                continue;
            }

            const QJsonObject o = v.toObject();
            const int id = o.value("id").toInt();
            const QString title = o.value("title").toString();
            const bool completed = o.value("completed").toBool();

            text += QString("#%1  %2  [%3]\n")
                        .arg(id)
                        .arg(title)
                        .arg(completed ? "已完成" : "未完成");
            ++count;
        }

        if (output) {
            output->setPlainText(text);
        }
        if (status) {
            status->setText(QString("成功，共 %1 条").arg(count));
        }
    }

    QNetworkAccessManager *m_manager  = nullptr; // 网络请求管理器，窗口生命周期内复用
    QPushButton *m_fetchBtn           = nullptr; // 在线请求按钮，用于请求中禁用/恢复
    QLabel *m_status                  = nullptr; // 状态标签
    QTextEdit *m_output               = nullptr; // 只读输出框
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    NetworkWindow w;
    w.resize(600, 400);
    w.show();

    return app.exec();
}