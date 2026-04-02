#include <QApplication>
#include <QWidget>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QFileDialog>
#include <QInputDialog>
#include <QFrame>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QRegularExpression>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QMessageBox>
#include <QDateTime>
#include <QTimer>
#include <mpv/client.h>
#include <clocale>

class IPTVPro : public QWidget {
    Q_OBJECT
    mpv_handle *mpv;
    QListWidget *lista;
    QLineEdit *txtBuscar;
    QLabel *lblVol, *lblCargando, *lblGrabando;
    QFrame *panelIzq, *videoContenedor;
    int volumen = 100;
    bool estaGrabando = false;
    
    // VARIABLES PARA EL CRONÓMETRO
    QTimer *timerREC;
    QDateTime tiempoInicioREC;

public:
    IPTVPro() {
        std::setlocale(LC_NUMERIC, "C");
        setWindowFlags(Qt::FramelessWindowHint);
        
        timerREC = new QTimer(this);

        // --- ESTILO MODERNO ---
        setStyleSheet(R"(
            QWidget { background-color: #121212; color: white; font-family: sans-serif; }
            QFrame#panelIzq { background-color: #1a1a1a; border-right: 1px solid #333; }
            QLineEdit { background: #252525; padding: 10px; border-radius: 6px; border: 1px solid #444; margin: 10px; color: white; }
            QListWidget { font-size: 17px; border: none; background: transparent; color: white; outline: none; }
            QListWidget::item { padding: 12px; border-radius: 5px; margin: 2px 10px; }
            QListWidget::item:selected { background: #3d5afe; color: white; font-weight: bold; border-radius: 4px; }
            QPushButton { background: #333; padding: 12px; border-radius: 6px; font-weight: bold; margin: 3px 10px; border: none; color: white; }
            QPushButton:hover { background: #444; }
        )");

        QHBoxLayout *layoutPrincipal = new QHBoxLayout(this);
        layoutPrincipal->setContentsMargins(0,0,0,0);
        layoutPrincipal->setSpacing(0);

        panelIzq = new QFrame();
        panelIzq->setObjectName("panelIzq");
        panelIzq->setFixedWidth(350);
        QVBoxLayout *vbox = new QVBoxLayout(panelIzq);

        txtBuscar = new QLineEdit();
        txtBuscar->setPlaceholderText("🔍 Buscar canal...");

        // --- INDICADORES JUNTOS (VOL Y REC) ---
        QHBoxLayout *hStatus = new QHBoxLayout();
        lblVol = new QLabel("VOL: 100%");
        lblVol->setStyleSheet("font-weight: bold; color: #00FF00; font-size: 15px;");
        
        lblGrabando = new QLabel("● REC 00:00");
        lblGrabando->setStyleSheet("font-weight: bold; color: #ff1744; font-size: 15px; padding-left: 10px;");
        lblGrabando->hide();

        hStatus->addWidget(lblVol);
        hStatus->addWidget(lblGrabando);
        hStatus->addStretch();

        lista = new QListWidget();
        QPushButton *btnFile = new QPushButton("ARCHIVO M3U");
        QPushButton *btnUrl = new QPushButton("URL M3U");
        QPushButton *btnXtream = new QPushButton("XTREAM CODES");
        QPushButton *btnClean = new QPushButton("LIMPIAR LISTA");
        QPushButton *btnExit = new QPushButton("SALIR (ESC)");

        vbox->addWidget(new QLabel(" <b style='font-size:18px; color:#3d5afe;'> IPTV PRO </b>"));
        vbox->addWidget(txtBuscar);
        vbox->addLayout(hStatus);
        vbox->addWidget(lista);
        vbox->addWidget(btnFile);
        vbox->addWidget(btnUrl);
        vbox->addWidget(btnXtream);
        vbox->addWidget(btnClean);
        vbox->addWidget(btnExit);

        videoContenedor = new QFrame();
        videoContenedor->setStyleSheet("background-color: black;");
        videoContenedor->setAttribute(Qt::WA_NativeWindow); 

        lblCargando = new QLabel("CONECTANDO...", videoContenedor);
        lblCargando->setAlignment(Qt::AlignCenter);
        lblCargando->setStyleSheet("font-size: 24px; color: #00FF00; background: rgba(0,0,0,180); border-radius: 10px;");
        lblCargando->setFixedSize(400, 100);
        lblCargando->hide();

        layoutPrincipal->addWidget(panelIzq);
        layoutPrincipal->addWidget(videoContenedor, 1);

        mpv = mpv_create();
        if (mpv) {
            int64_t wid = videoContenedor->winId();
            mpv_set_option(mpv, "wid", MPV_FORMAT_INT64, &wid);
            mpv_set_option_string(mpv, "vo", "gpu");
            mpv_set_option_string(mpv, "hwdec", "auto-safe");
            mpv_set_option_string(mpv, "user-agent", "IPTVSmartersPro");
            mpv_observe_property(mpv, 0, "buffering-progress", MPV_FORMAT_INT64);
            mpv_initialize(mpv);
        }

        initDB(); cargarCanales();
        QTimer *timerEvents = new QTimer(this);
        connect(timerEvents, &QTimer::timeout, this, &IPTVPro::manejarEventosMPV);
        timerEvents->start(50);

        // CONEXIONES
        connect(txtBuscar, &QLineEdit::textChanged, this, &IPTVPro::filtrarBusqueda);
        connect(btnFile, &QPushButton::clicked, this, &IPTVPro::importarM3UFile);
        connect(btnUrl, &QPushButton::clicked, this, &IPTVPro::importarM3UUrl);
        connect(btnXtream, &QPushButton::clicked, this, &IPTVPro::importarXtream);
        connect(btnClean, &QPushButton::clicked, this, [this](){ QSqlQuery q; q.exec("DELETE FROM canales"); cargarCanales(); });
        connect(btnExit, &QPushButton::clicked, qApp, &QApplication::quit);
        connect(lista, &QListWidget::itemDoubleClicked, this, &IPTVPro::reproducirSeleccionado);
        
        connect(timerREC, &QTimer::timeout, this, [this]() {
            int secs = tiempoInicioREC.secsTo(QDateTime::currentDateTime());
            lblGrabando->setText(QString(" ● REC %1:%2")
                                .arg(secs / 60, 2, 10, QChar('0'))
                                .arg(secs % 60, 2, 10, QChar('0')));
        });

        lista->setFocus();
        showFullScreen(); 
    }
protected:
    void keyPressEvent(QKeyEvent *e) override {
        if (e->key() == Qt::Key_Escape) qApp->quit();
        
        // CTRL + F: Alternar Pantalla completa / Ventana
        if (e->modifiers() & Qt::ControlModifier && e->key() == Qt::Key_F) {
            bool visible = panelIzq->isVisible();
            panelIzq->setVisible(!visible);
            if (visible) {
                showFullScreen();
                setCursor(Qt::BlankCursor);
            } else {
                showMaximized();
                setCursor(Qt::ArrowCursor);
            }
            lblCargando->move((videoContenedor->width() - lblCargando->width()) / 2,
                              (videoContenedor->height() - lblCargando->height()) / 2);
            return;
        }

        // CTRL + R: Grabación con Cronómetro Estable
        if (e->modifiers() & Qt::ControlModifier && e->key() == Qt::Key_R) {
            if (!estaGrabando) {
                QString nom = lista->currentItem() ? lista->currentItem()->text().replace(" ", "_") : "rec";
                QString path = QDir::homePath() + "/REC_" + nom + "_" + QDateTime::currentDateTime().toString("HHmmss") + ".ts";
                const char *cmd[] = {"set", "stream-record", path.toUtf8().data(), NULL};
                mpv_command(mpv, cmd);

                estaGrabando = true;
                tiempoInicioREC = QDateTime::currentDateTime();
                lblGrabando->setText(" ● REC 00:00");
                lblGrabando->show();
                timerREC->start(1000);
            } else {
                const char *cmd[] = {"set", "stream-record", "", NULL};
                mpv_command(mpv, cmd);

                estaGrabando = false;
                timerREC->stop();
                lblGrabando->hide();
                QMessageBox::information(this, "Grabación", "Guardada en tu carpeta personal.");
            }
            return;
        }

        if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) reproducirSeleccionado();
        
        if (e->key() == Qt::Key_Plus || e->key() == Qt::Key_Equal) {
            volumen = qMin(130, volumen + 5); 
            int64_t v = volumen;
            mpv_set_property(mpv, "volume", MPV_FORMAT_INT64, &v);
            lblVol->setText(QString("VOL: %1%").arg(volumen));
        }
        if (e->key() == Qt::Key_Minus) {
            volumen = qMax(0, volumen - 5); 
            int64_t v = volumen;
            mpv_set_property(mpv, "volume", MPV_FORMAT_INT64, &v);
            lblVol->setText(QString("VOL: %1%").arg(volumen));
        }
        
        if (!txtBuscar->hasFocus()) lista->setFocus();
        QWidget::keyPressEvent(e);
    }

private slots:
    void manejarEventosMPV() {
        while (mpv) {
            mpv_event *event = mpv_wait_event(mpv, 0);
            if (event->event_id == MPV_EVENT_NONE) break;
            if (event->event_id == MPV_EVENT_PROPERTY_CHANGE) {
                mpv_event_property *prop = (mpv_event_property *)event->data;
                if (QString(prop->name) == "buffering-progress") {
                    int64_t *prog = (int64_t *)prop->data;
                    if (prog && *prog < 100) { 
                        lblCargando->setText(QString("CARGANDO: %1%").arg(*prog)); 
                        lblCargando->show(); 
                    } else { lblCargando->hide(); }
                }
            }
        }
    }

    void filtrarBusqueda(const QString &t) {
        for(int i=0; i<lista->count(); ++i) 
            lista->item(i)->setHidden(!lista->item(i)->text().contains(t, Qt::CaseInsensitive));
    }

    void initDB() {
        QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE");
        db.setDatabaseName(QDir::homePath() + "/iptv_data.db");
        if(db.open()){
            QSqlQuery q; q.exec("CREATE TABLE IF NOT EXISTS canales (nombre TEXT, url TEXT)");
        }
    }

    void cargarCanales() {
        lista->clear();
        QSqlQuery q("SELECT nombre FROM canales ORDER BY nombre ASC");
        while (q.next()) lista->addItem(q.value(0).toString());
        if(lista->count() > 0) lista->setCurrentRow(0);
    }

    void reproducirSeleccionado() {
        if (!lista->currentItem()) return;
        QSqlQuery q; q.prepare("SELECT url FROM canales WHERE nombre = ?");
        q.addBindValue(lista->currentItem()->text());
        if(q.exec() && q.next()) {
            const char *cmd[] = {"loadfile", q.value(0).toString().toUtf8().data(), nullptr};
            mpv_command(mpv, cmd);
        }
    }

    void importarM3UFile() {
        QString path = QFileDialog::getOpenFileName(this, "M3U", "", "*.m3u");
        if(path.isEmpty()) return;
        QFile f(path); if(f.open(QIODevice::ReadOnly)){
            QTextStream in(&f); QSqlQuery q;
            while(!in.atEnd()){
                QString line = in.readLine();
                if(line.startsWith("#EXTINF")) {
                    QString n = line.section(',', 1); QString u = in.readLine();
                    q.prepare("INSERT INTO canales VALUES(?,?)"); 
                    q.addBindValue(n); q.addBindValue(u); q.exec();
                }
            }
            cargarCanales();
        }
    }

    void importarM3UUrl() {
        bool ok; QString url = QInputDialog::getText(this, "URL", "Link:", QLineEdit::Normal, "", &ok);
        if(!ok || url.isEmpty()) return;
        QNetworkAccessManager *mgr = new QNetworkAccessManager(this);
        connect(mgr, &QNetworkAccessManager::finished, this, [this, mgr](QNetworkReply *r){
            if(r->error() == QNetworkReply::NoError){
                QTextStream in(r->readAll()); QSqlQuery q;
                while(!in.atEnd()){
                    QString l = in.readLine(); if(l.startsWith("#EXTINF")){
                        QString n = l.section(',', 1); QString u = in.readLine();
                        q.prepare("INSERT INTO canales VALUES(?,?)"); 
                        q.addBindValue(n); q.addBindValue(u); q.exec();
                    }
                }
                cargarCanales();
            }
            r->deleteLater(); mgr->deleteLater();
        });
        mgr->get(QNetworkRequest(QUrl(url)));
    }

    void importarXtream() {
        bool o1, o2, o3;
        QString h = QInputDialog::getText(this, "Host", "http://...", QLineEdit::Normal, "", &o1);
        QString u = QInputDialog::getText(this, "User", "", QLineEdit::Normal, "", &o2);
        QString p = QInputDialog::getText(this, "Pass", "", QLineEdit::Password, "", &o3);
        if(!o1 || !o2 || !o3) return;
        QNetworkAccessManager *mgr = new QNetworkAccessManager(this);
        connect(mgr, &QNetworkAccessManager::finished, this, [this, mgr, h, u, p](QNetworkReply *r){
            if(r->error() == QNetworkReply::NoError){
                QJsonArray arr = QJsonDocument::fromJson(r->readAll()).array(); QSqlQuery q;
                for(int i=0; i<arr.size(); ++i){
                    QJsonObject o = arr[i].toObject();
                    QString stream = QString("%1/live/%2/%3/%4.ts").arg(h,u,p,QString::number(o["stream_id"].toInt()));
                    q.prepare("INSERT INTO canales VALUES(?,?)"); 
                    q.addBindValue(o["name"].toString()); q.addBindValue(stream); q.exec();
                }
                cargarCanales();
            }
            r->deleteLater(); mgr->deleteLater();
        });
        mgr->get(QNetworkRequest(QUrl(QString("%1/player_api.php?username=%2&password=%3&action=get_live_streams").arg(h,u,p))));
    }

public:
    ~IPTVPro() { if(mpv) mpv_terminate_destroy(mpv); }
};

int main(int argc, char *argv[]) {
    // Optimización para pantallas de PC modernas (High DPI)
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);

    QApplication app(argc, argv);
    IPTVPro w;
    w.show();
    return app.exec();
}

#include "main.moc"
