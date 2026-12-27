#include <QApplication>                 // GUI 应用对象，负责启动主事件循环
#include <QWidget>                      // 所有界面控件的基类
#include <QVBoxLayout>                  // 垂直布局管理器
#include <QHBoxLayout>                  // 水平布局管理器
#include <QPushButton>                  // 按钮控件
#include <QLabel>                       // 状态标签、界面时钟标签
#include <QTextEdit>                    // 多行只读输出框
#include <QTimer>                       // 界面时钟定时器、本地慢速服务延迟定时器
#include <QTime>                        // 当前时间格式化
#include <QPointer>                     // 观察 QObject 生命周期，对象销毁后自动置空
#include <QNetworkAccessManager>        // 网络请求管理器（负责发出 GET 等请求）
#include <QNetworkRequest>              // 请求配置对象（URL、请求头、超时）
#include <QNetworkReply>                // 响应对象，继承 QIODevice 和 QObject
#include <QTcpServer>                   // 本地延迟 HTTP 服务器
#include <QTcpSocket>                   // 本地服务器接受的客户端连接套接字
#include <QHostAddress>                 // 主机地址枚举（LocalHost 回环地址）
#include <QAbstractSocket>              // 套接字状态枚举（ConnectedState 等）
#include <QJsonDocument>                // JSON 根文档
#include <QJsonObject>                  // JSON 对象
#include <QJsonArray>                   // JSON 数组
#include <QJsonValue>                   // JSON 值
#include <QJsonParseError>              // JSON 解析错误信息
#include <QUrl>                         // URL 类型
#include <QString>                      // 字符串
#include <QByteArray>                   // 字节数组
#include <QVariant>                     // QNetworkReply::attribute() 返回值类型
#include <QDebug>                       // qDebug / qWarning

// ============================================================
// NetAsyncUiLab 的程序入口：界面异步 HTTP 请求、真实取消与离线模拟数据演示
//
// 要点：
// 1. 内置 QTcpServer 延迟 3 秒响应，点击取消由 abort() 触发 OperationCanceledError。
// 2. 离线模拟只解析本地 JSON，不经过真实请求，也不会产生 QNetworkReply 的取消与完成信号。
// ============================================================

// ============================================================
// 主窗口：演示 Qt Network 异步请求 + 真实取消 + 本地慢速 HTTP 服务 + 离线 JSON
//
// 三个按钮职责清晰分离：
// 1. “在线获取 JSON（公网）”：
//    请求 jsonplaceholder.typicode.com，验证真实外网异步请求、成功/失败/TLS/超时；
// 2. “本地慢速请求(3s)”：
//    使用内置 QTcpServer 监听 127.0.0.1 随机端口，收到请求后故意延迟 3 秒，
//    再返回真实 HTTP 200 + JSON。点击“取消请求”时走的是真实的 QNetworkReply::abort()，
//    可稳定复现 OperationCanceledError 和收尾逻辑；
// 3. “离线模拟数据”：
//    完全不经过网络，直接解析内置 JSON，作为断网兜底。
//
// 设计动机：为什么不用 QTimer 假装慢速请求？
// 因为假定时器不会触发真实的 QNetworkReply::abort()/finished，
// 测不到 Qt Network 的取消错误码和 Reply 生命周期；
// 用本地慢速 HTTP 服务则全程走真实网络栈。
//
// 说明：
// 本类没有自定义信号，所有 connect 都使用新式函数指针/Lambda，
// 因此不需要 Q_OBJECT 和 moc 生成代码。
// ============================================================
class NetWindow : public QWidget {
public:
    explicit NetWindow(QWidget *parent = nullptr)
        : QWidget(parent) {
        setWindowTitle("Qt Network 异步演示（规范+通俗）");

        // 根布局：顶部按钮区 + 输出区 + 底部界面时钟。
        auto *root = new QVBoxLayout(this);

        // ------------------------------------------------------------
        // 顶部操作区：
        // 公网获取、本地慢速请求、取消、离线模拟、状态标签。
        // ------------------------------------------------------------
        auto *bar = new QHBoxLayout;

        m_fetchBtn     = new QPushButton("在线获取 JSON（公网）", this);
        m_slowLocalBtn = new QPushButton("本地慢速请求(3s)", this);
        m_cancelBtn    = new QPushButton("取消请求", this);
        m_mockBtn      = new QPushButton("离线模拟数据", this);
        m_status       = new QLabel("就绪", this);

        // 初始没有进行中的请求，取消按钮不可用。
        m_cancelBtn->setEnabled(false);

        bar->addWidget(m_fetchBtn);
        bar->addWidget(m_slowLocalBtn);
        bar->addWidget(m_cancelBtn);
        bar->addWidget(m_mockBtn);
        bar->addWidget(m_status, 1); // stretch=1，状态标签占据剩余宽度
        root->addLayout(bar);

        // ------------------------------------------------------------
        // 输出区域：只读文本框，显示 JSON 解析结果或错误信息
        // ------------------------------------------------------------
        m_output = new QTextEdit(this);
        m_output->setReadOnly(true);
        root->addWidget(m_output);

        // ------------------------------------------------------------
        // 界面时钟：每 100ms 刷新一次
        // 目的：证明网络等待或本地 3 秒慢速请求期间，
        // 主线程事件循环依然在运转，界面没有卡死。
        // ------------------------------------------------------------
        auto *clockLabel = new QLabel(this);
        root->addWidget(clockLabel);

        // 先设置一次初始时间，避免启动后前 100ms 标签为空。
        clockLabel->setText("界面时间：" +
                            QTime::currentTime().toString("hh:mm:ss.zzz"));

        auto *clockTimer = new QTimer(this);
        connect(clockTimer, &QTimer::timeout, this, [clockLabel]() {
            clockLabel->setText("界面时间：" +
                                QTime::currentTime().toString("hh:mm:ss.zzz"));
        });
        clockTimer->start(100);

        // ------------------------------------------------------------
        // 网络请求管理器：
        // 整个窗口生命周期复用一个实例，以 this 为 parent，
        // 窗口销毁时自动析构。
        // ------------------------------------------------------------
        m_manager = new QNetworkAccessManager(this);

        // ------------------------------------------------------------
        // 本地慢速 HTTP 服务器：
        // - 监听 127.0.0.1 的随机空闲端口（端口传 0 由系统分配）；
        // - 收到连接后延迟 3 秒再返回真实 HTTP 200 + JSON；
        // - 让“取消请求”操作的是真实 QNetworkReply，而不是假定时器。
        // ------------------------------------------------------------
        m_slowServer = new QTcpServer(this);
        connect(m_slowServer, &QTcpServer::newConnection,
                this, &NetWindow::onSlowServerNewConnection);

        // 监听失败时打印警告，方便排查端口/系统限制。
        if (!m_slowServer->listen(QHostAddress::LocalHost, 0)) {
            qWarning() << "本地慢速服务器监听失败:"
                       << m_slowServer->errorString();
        }

        // 按钮信号与槽连接
        connect(m_fetchBtn, &QPushButton::clicked,
                this, &NetWindow::startPublicRequest);
        connect(m_slowLocalBtn, &QPushButton::clicked,
                this, &NetWindow::startSlowLocalRequest);
        connect(m_cancelBtn, &QPushButton::clicked,
                this, &NetWindow::cancelRequest);
        connect(m_mockBtn, &QPushButton::clicked,
                this, &NetWindow::showMock);
    }

private:
    // ------------------------------------------------------------
    // 统一设置“是否有请求进行中”的按钮状态
    //
    // busy=true：
    //   - 禁用公网/本地慢速/离线按钮，避免并发请求或覆盖结果；
    //   - 启用取消按钮。
    // busy=false：
    //   - 恢复三个发起按钮；
    //   - 禁用取消按钮。
    // ------------------------------------------------------------
    void setBusy(bool busy) {
        m_fetchBtn->setEnabled(!busy);
        m_slowLocalBtn->setEnabled(!busy);
        m_mockBtn->setEnabled(!busy);
        m_cancelBtn->setEnabled(busy);
    }

    // ------------------------------------------------------------
    // 发起公网 JSON 请求
    // ------------------------------------------------------------
    void startPublicRequest() {
        startRequestWithUrl(
            QUrl("https://jsonplaceholder.typicode.com/todos"),
            QStringLiteral("公网请求中..."));
    }

    // ------------------------------------------------------------
    // 发起本地慢速请求
    // URL 指向本实验内置 QTcpServer 的 127.0.0.1 随机端口，
    // 服务端故意延迟 3 秒返回，提供稳定可取消窗口。
    // ------------------------------------------------------------
    void startSlowLocalRequest() {
        if (!m_slowServer || !m_slowServer->isListening()) {
            m_status->setText("本地慢速服务器未启动");
            return;
        }

        const QUrl url(
            QStringLiteral("http://127.0.0.1:%1/slow")
                .arg(m_slowServer->serverPort()));

        startRequestWithUrl(
            url,
            QStringLiteral("本地慢速请求中（3 秒内可取消）..."));
    }

    // ------------------------------------------------------------
    // 通用请求入口：
    // 公网请求和本地慢速请求都走这里，统一处理：
    // 1. 防止重复发起；
    // 2. 设置 Accept 头和 5 秒传输超时；
    // 3. 用 QPointer 观察 Reply 生命周期；
    // 4. 连接下载进度与 finished；
    // 5. 统一处理成功、HTTP 错误、传输错误、主动取消；
    // 6. 读取数据后 deleteLater 回收 Reply。
    // ------------------------------------------------------------
    void startRequestWithUrl(const QUrl &url, const QString &busyText) {
        // 已有未完成请求时不重复发起：
        // 否则会覆盖 m_reply 导致旧请求无法取消，也会产生多条并发结果。
        if (m_reply) {
            return;
        }

        // 1. 构造请求
        QNetworkRequest req(url);

        // GET 请求没有请求体，设置 Accept 头表示期望 JSON 响应；
        // 比设置 Content-Type 更符合 HTTP 语义。
        req.setRawHeader("Accept", "application/json");

        // 传输超时：5 秒内未完成则视为超时。
        // 本地慢速请求 3 秒返回，不会被该超时打断。
        req.setTransferTimeout(5000);

        // 2. 发起请求：立即返回 QNetworkReply*，此时数据尚未到达。
        // 用 QPointer 观察其生命周期，Reply 销毁后自动置空，避免野指针。
        m_reply = m_manager->get(req);
        QNetworkReply *reply = m_reply;

        // 3. 更新界面为“忙碌中”。
        setBusy(true);
        m_status->setText(busyText);

        // 4. 连接下载进度信号：
        // 小接口通常很快，但写法通用；
        // total <= 0 表示总大小未知（例如分块传输），此时不更新状态。
        connect(reply, &QNetworkReply::downloadProgress,
                this, [this](qint64 received, qint64 total) {
                    if (total > 0) {
                        // 多参数 arg(a, b) 替代链式 .arg().arg()，
                        // 避免额外临时字符串，也消除 clazy-qstring-arg 警告。
                        m_status->setText(
                            QString("下载中：%1 / %2").arg(received, total));
                    }
                });

        // 5. 统一在 finished 处理所有结束情况：
        // - 成功；
        // - HTTP 4xx/5xx；
        // - DNS/连接/TLS/超时错误；
        // - 用户点击取消触发 abort()。
        //
        // Lambda 捕获 reply 原始指针用于读取；
        // context 为 this：窗口销毁时连接自动断开，避免悬空调用。
        connect(reply, &QNetworkReply::finished, this,
                [this, reply]() {
                    // 恢复按钮状态
                    setBusy(false);

                    // 判断是否是用户主动取消：
                    // abort() 会触发 finished，错误类型为 OperationCanceledError。
                    const bool canceled =
                        (reply->error() == QNetworkReply::OperationCanceledError);

                    // 读取响应体：必须在 deleteLater 之前读取。
                    const QByteArray data = reply->readAll();

                    // 读取 HTTP 状态码：
                    // 若请求未到达 HTTP 层（DNS 失败、连接失败、TLS 失败、超时、取消），
                    // 该属性通常无效，toInt() 得到 0。
                    const int httpStatus = reply->attribute(
                                                    QNetworkRequest::HttpStatusCodeAttribute)
                                               .toInt();

                    // 判断错误：传输层错误 或 HTTP 4xx/5xx。
                    if (reply->error() != QNetworkReply::NoError ||
                        httpStatus >= 400) {
                        if (canceled) {
                            m_status->setText("已取消");
                            m_output->setPlainText("请求已被用户取消。");
                        } else {
                            m_status->setText("请求失败：" + reply->errorString());

                            // 多参数 arg(a, b, c) 替代链式 .arg().arg().arg()。
                            m_output->setPlainText(
                                QString("错误：%1\nHTTP 状态：%2\n响应片段：\n%3")
                                    .arg(reply->errorString(),
                                         QString::number(httpStatus),
                                         QString::fromUtf8(data.left(300))));
                        }
                    } else {
                        // 成功：解析 JSON 并显示；
                        // showParsedJson 内部会更新最终状态。
                        showParsedJson(data);
                    }

                    // 清理观察指针并释放 Reply。
                    // m_reply 是 QPointer，与 reply 比较后置空，避免悬空。
                    if (m_reply == reply) {
                        m_reply = nullptr;
                    }

                    // 必须回收 Reply，否则泄漏；
                    // 用 deleteLater 避免在信号回调中途直接 delete。
                    reply->deleteLater();
                });
    }

    // ------------------------------------------------------------
    // 本地慢速服务器收到新连接
    //
    // 实现细节：
    // 1. 取出 pending 的连接套接字；
    // 2. 读掉客户端发来的请求数据，避免接收缓冲区堆积；
    // 3. 客户端断开时自动 deleteLater 回收套接字；
    // 4. 用 QTimer::singleShot(3000, socket, ...) 延迟 3 秒写回响应：
    //    - 以 socket 为 context：若客户端提前 abort 导致 socket 销毁，
    //      定时器自动取消，不会访问悬空对象；
    //    - 再用 QPointer 二次防御；
    // 5. 写回标准 HTTP/1.1 200 响应，带 Content-Length 和 Connection: close。
    // ------------------------------------------------------------
    void onSlowServerNewConnection() {
        while (m_slowServer->hasPendingConnections()) {
            QTcpSocket *socket = m_slowServer->nextPendingConnection();

            // 读掉客户端请求数据（GET 请求头通常一次到达）。
            connect(socket, &QTcpSocket::readyRead, socket, [socket]() {
                socket->readAll();
            });

            // 客户端断开后回收套接字。
            connect(socket, &QTcpSocket::disconnected,
                    socket, &QObject::deleteLater);

            // 准备返回的 JSON 数据。
            const QByteArray payload = R"([
                {"id": 101, "title": "本地慢速任务 A", "completed": false},
                {"id": 102, "title": "本地慢速任务 B", "completed": true}
            ])";

            // 拼装完整 HTTP/1.1 响应。
            const QByteArray response =
                QByteArray("HTTP/1.1 200 OK\r\n"
                           "Content-Type: application/json; charset=utf-8\r\n"
                           "Content-Length: ") +
                QByteArray::number(static_cast<qlonglong>(payload.size())) +
                "\r\n"
                "Connection: close\r\n\r\n" +
                payload;

            // QPointer 观察 socket，防止 3 秒内客户端取消导致 socket 已销毁。
            QPointer<QTcpSocket> guard(socket);

            // 延迟 3 秒写回响应。
            // 以 socket 为 context：socket 销毁则定时器自动取消。
            QTimer::singleShot(3000, socket, [guard, response]() {
                if (!guard) {
                    return;
                }
                if (guard->state() != QAbstractSocket::ConnectedState) {
                    return;
                }

                guard->write(response);
                guard->disconnectFromHost(); // 写完关闭连接
            });
        }
    }

    // ------------------------------------------------------------
    // 取消当前请求
    // ------------------------------------------------------------
    void cancelRequest() {
        if (m_reply) {
            m_status->setText("正在取消...");

            // 立即禁用取消按钮，防止重复点击多次 abort()。
            m_cancelBtn->setEnabled(false);

            // abort() 会让 Reply 以 OperationCanceledError 结束，
            // 随后 finished 回调统一收尾（恢复按钮、显示“已取消”）。
            // 对于本地慢速请求，abort 会断开连接，
            // 服务端 socket 随之 disconnected，3 秒定时器自动取消。
            m_reply->abort();
        }
    }

    // ------------------------------------------------------------
    // 离线模拟数据：不经过网络，直接解析内置 JSON
    // 用于断网/离线环境下练 JSON 解析和界面刷新。
    // ------------------------------------------------------------
    void showMock() {
        const QByteArray mock = R"([
            {"id": 1, "title": "离线任务 A", "completed": false},
            {"id": 2, "title": "离线任务 B", "completed": true}
        ])";
        showParsedJson(mock);
    }

    // ------------------------------------------------------------
    // 解析并显示 JSON
    // 兼容顶层是数组或单个对象；其他顶层类型明确提示不支持。
    // ------------------------------------------------------------
    void showParsedJson(const QByteArray &data) {
        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(data, &err);

        if (err.error != QJsonParseError::NoError) {
            m_status->setText("JSON 解析失败");
            m_output->setPlainText(
                "JSON 解析错误：" + err.errorString() +
                "\n原始片段：\n" +
                QString::fromUtf8(data.left(300)));
            return;
        }

        QString text;
        int count = 0;

        // 顶层是数组
        if (doc.isArray()) {
            for (const QJsonValue &v : doc.array()) {
                if (!v.isObject()) {
                    continue;
                }

                const QJsonObject o = v.toObject();
                const QString idStr = QString::number(o.value("id").toInt());
                const QString title = o.value("title").toString();
                const QString completed =
                    o.value("completed").toBool()
                        ? QStringLiteral("已完成")
                        : QStringLiteral("未完成");

                // 多参数 arg(a, b, c)，避免链式 .arg() 产生临时对象。
                text += QStringLiteral("#%1  %2  [%3]\n")
                            .arg(idStr, title, completed);
                ++count;
            }
        } else if (doc.isObject()) {
            // 顶层是单个对象，包装成一条处理。
            const QJsonObject o = doc.object();
            const QString idStr = QString::number(o.value("id").toInt());
            const QString title = o.value("title").toString();
            const QString completed =
                o.value("completed").toBool()
                    ? QStringLiteral("已完成")
                    : QStringLiteral("未完成");

            text += QStringLiteral("#%1  %2  [%3]\n")
                        .arg(idStr, title, completed);
            count = 1;
        } else {
            // 顶层既不是数组也不是对象，例如字符串/数字/null。
            m_status->setText("JSON 顶层类型不支持");
            m_output->setPlainText("JSON 顶层既不是数组也不是对象。");
            return;
        }

        m_output->setPlainText(text.isEmpty() ? "（无数据）" : text);
        m_status->setText(QString("解析完成，共 %1 条").arg(count));
    }

private:
    QNetworkAccessManager *m_manager = nullptr; // 网络请求管理器，窗口生命周期内复用

    // QPointer 在 Reply 被销毁后自动置空，避免野指针；
    // 请求进行中用于判断是否已有未完成请求，并用于取消。
    QPointer<QNetworkReply> m_reply;

    QTcpServer *m_slowServer = nullptr; // 本地延迟 HTTP 服务器，用于稳定测试取消

    QPushButton *m_fetchBtn     = nullptr; // 公网请求按钮
    QPushButton *m_slowLocalBtn = nullptr; // 本地慢速请求按钮
    QPushButton *m_cancelBtn    = nullptr; // 取消按钮
    QPushButton *m_mockBtn      = nullptr; // 离线模拟按钮
    QLabel      *m_status       = nullptr; // 状态标签
    QTextEdit   *m_output       = nullptr; // 只读输出框
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    NetWindow w;
    w.resize(820, 480);
    w.show();

    return app.exec();
}