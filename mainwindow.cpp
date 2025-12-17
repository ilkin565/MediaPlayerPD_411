#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QStyle>
#include <QFileDialog>
#include <QTime>
#include <QMediaPlayer>
#include <QEventLoop>
#include <QTimer>
#include <QApplication>
#include <QDir>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    ui->pushButtonAdd->setIcon(style()->standardIcon(QStyle::SP_DriveCDIcon));
    ui->pushButtonPrev->setIcon(style()->standardIcon(QStyle::SP_MediaSeekBackward));
    ui->pushButtonNext->setIcon(style()->standardIcon(QStyle::SP_MediaSeekForward));
    ui->pushButtonPlay->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    ui->pushButtonPause->setIcon(style()->standardIcon(QStyle::SP_MediaPause));
    ui->pushButtonStop->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    ui->pushButtonMute->setIcon(style()->standardIcon(QStyle::SP_MediaVolume));

    m_player = new QMediaPlayer();
    m_player->setVolume(70);
    ui->labelVolume->setText(QString("Volume: ").append(QString::number(m_player->volume())).append("%"));
    ui->horizontalSliderVolume->setValue(m_player->volume());

    m_isMuted = false;
    m_previousVolume = m_player->volume();

    m_playlist_model = new QStandardItemModel(this);
    initPlaylist();
    /*this->ui->tableViewPlaylist->setModel(m_playlist_model);
    m_playlist_model->setHorizontalHeaderLabels(QStringList() << "Audio track" << "File path" << "Duration");
    this->ui->tableViewPlaylist->setEditTriggers(QAbstractItemView::NoEditTriggers);
    this->ui->tableViewPlaylist->setSelectionBehavior(QAbstractItemView::SelectRows);

    this->ui->tableViewPlaylist->hideColumn(1);
    int duration_width = 64;
    this->ui->tableViewPlaylist->setColumnWidth(2, duration_width);
    this->ui->tableViewPlaylist->setColumnWidth(0, this->ui->tableViewPlaylist->width()-duration_width*1.7);*/

    m_playlist = new QMediaPlaylist(m_player);
    m_player->setPlaylist(m_playlist);

    connect(this->ui->pushButtonPrev, &QPushButton::clicked, this->m_playlist, &QMediaPlaylist::previous);
    connect(this->ui->pushButtonNext, &QPushButton::clicked, this->m_playlist, &QMediaPlaylist::next);
    connect(this->m_playlist, &QMediaPlaylist::currentIndexChanged, this->ui->tableViewPlaylist, &QTableView::selectRow);
    connect(this->ui->tableViewPlaylist, &QTableView::doubleClicked,
            [this](const QModelIndex& index){m_playlist->setCurrentIndex(index.row()); this->m_player->play();}
            );
    connect(this->m_player, &QMediaPlayer::currentMediaChanged,
            [this](const QMediaContent& media)
    {
        this->ui->labelFilename->setText(media.canonicalUrl().toString());
        this->setWindowTitle(this->ui->labelFilename->text().split('/').last());
    }
            );

    connect(m_player, &QMediaPlayer::durationChanged,
            [this](qint64 duration){
                ui->horizontalSliderTime->setMaximum(duration);
                ui->labelDuration->setText(formatTime(duration));
            });

    connect(m_player, &QMediaPlayer::positionChanged,
            [this](qint64 position){
                if(!ui->horizontalSliderTime->isSliderDown()) {
                    ui->horizontalSliderTime->setValue(position);
                }
                ui->labelTime->setText(formatTime(position));
            });

    shuffle = false;
    loop = false;

    loadPlaylist("playlist.m3u");
}

MainWindow::~MainWindow()
{
    savePlaylist("playlist.m3u");
    delete m_playlist_model;
    delete m_playlist;
    delete m_player;
    delete ui;
}

void MainWindow::initPlaylist()
{
    this->ui->tableViewPlaylist->setModel(m_playlist_model);
    m_playlist_model->setHorizontalHeaderLabels(QStringList() << "Audio track" << "File path" << "Duration");
    this->ui->tableViewPlaylist->setEditTriggers(QAbstractItemView::NoEditTriggers);
    this->ui->tableViewPlaylist->setSelectionBehavior(QAbstractItemView::SelectRows);

    this->ui->tableViewPlaylist->hideColumn(1);
    int duration_width = 64;
    this->ui->tableViewPlaylist->setColumnWidth(2, duration_width);
    this->ui->tableViewPlaylist->setColumnWidth(0, this->ui->tableViewPlaylist->width()-duration_width*1.7);
}

QString MainWindow::formatTime(qint64 milliseconds) {
    QTime time(0, 0, 0);
    time = time.addMSecs(milliseconds);
    if(milliseconds >= 3600000) {
        return time.toString("hh:mm:ss");
    } else {
        return time.toString("mm:ss");
    }
}

bool isAudioExtension(const QString& filename)
{
    if(filename.split('.').last() == "mp3")return true;
    if(filename.split('.').last() == "flac")return true;
    if(filename.split('.').last() == "flacc")return true;
    return false;
}

void MainWindow::loadFileToPlaylist(const QString &filename)
{
    if(!isAudioExtension(filename))return;
    m_playlist->addMedia(QUrl(filename));
    QList<QStandardItem*> items;
    items.append(new QStandardItem(QDir(filename).dirName()));
    items.append(new QStandardItem(filename));

    QMediaPlayer tempPlayer;
    tempPlayer.setMedia(QUrl(filename));

    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);

    QObject::connect(&tempPlayer, &QMediaPlayer::mediaStatusChanged,
                     [&loop, &tempPlayer, &items](QMediaPlayer::MediaStatus status){
                         if(status == QMediaPlayer::LoadedMedia) {
                             qint64 duration = tempPlayer.duration();
                             QString durationStr = QTime(0, 0, 0).addMSecs(duration).toString("mm:ss");
                             items.append(new QStandardItem(durationStr));
                             loop.quit();
                         }
                     });

    timer.start(2000);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    loop.exec();

    m_playlist_model->appendRow(items);
}

void MainWindow::savePlaylist(const QString &filename)
{
    QString format = filename.split('.').last();
    QUrl url = QUrl::fromLocalFile(filename);
    bool result = m_playlist->save(url, format.toStdString().c_str());
}

void MainWindow::loadPlaylist(const QString &filename)
{
    //QVector<QString> lines =
    m_playlist->load(QUrl::fromLocalFile(filename));
    int n = m_playlist->mediaCount();
    for(int i=0;i<n; i ++)
    {
        QList<QStandardItem*> item;
        item.append(new QStandardItem(m_playlist->media(i).canonicalUrl().fileName()));
        item.append(new QStandardItem(m_playlist->media(i).canonicalUrl().path()));
        m_playlist_model->appendRow(item);
    }
}

QVector<QString> MainWindow::loadPlaylistToArray(const QString &filename)
{
    QFile file(filename);
    file.open(QIODevice::ReadOnly);
    QList<QString> lines;
    while(!file.atEnd())
    {
        QByteArray line = file.readLine();
        lines.append(line);
    }
    file.close();
    return lines.toVector();
}

void MainWindow::on_pushButtonAdd_clicked()
{
    QStringList files = QFileDialog::getOpenFileNames
            (
                this,
                "Open file",
                "D:\\Users\\User\\Music\\",
                "Audio files (*.mp3 *.flac *.flacc);; mp3 (*.mp3);; Flac (*.flac *.flacc)"
            );
    for(QString file:files)
    {
        loadFileToPlaylist(file);
    }
}

void MainWindow::on_pushButtonPlay_clicked()
{
    this->m_player->play();
}

void MainWindow::on_pushButtonPause_clicked()
{
    this->m_player->pause();
}

void MainWindow::on_pushButtonStop_clicked()
{
    this->m_player->stop();
    ui->horizontalSliderTime->setValue(0);
    ui->labelTime->setText("00:00");
}

void MainWindow::on_horizontalSliderVolume_valueChanged(int value)
{
    m_player->setVolume(value);
    ui->labelVolume->setText(QString("Volume: ").append(QString::number(value)).append("%"));

    if(m_isMuted && value > 0) {
        m_isMuted = false;
        ui->pushButtonMute->setIcon(style()->standardIcon(QStyle::SP_MediaVolume));
    }
    else if(!m_isMuted && value == 0) {
        m_isMuted = true;
        ui->pushButtonMute->setIcon(style()->standardIcon(QStyle::SP_MediaVolumeMuted));
    }
}

void MainWindow::on_horizontalSliderTime_sliderMoved(int position)
{
    m_player->setPosition(position);
    ui->labelTime->setText(formatTime(position));
}

void MainWindow::on_horizontalSliderTime_valueChanged(int value)
{
    if (QApplication::mouseButtons() & Qt::LeftButton) {
        m_player->setPosition(value);
        ui->labelTime->setText(formatTime(value));
    }
}

void MainWindow::on_pushButtonMute_clicked()
{
    if(!m_isMuted) {
        m_previousVolume = m_player->volume();
        m_player->setVolume(0);
        ui->horizontalSliderVolume->setValue(0);
        ui->labelVolume->setText(QString("Volume: 0%"));
        m_isMuted = true;
        ui->pushButtonMute->setIcon(style()->standardIcon(QStyle::SP_MediaVolumeMuted));
    } else {
        m_player->setVolume(m_previousVolume);
        ui->horizontalSliderVolume->setValue(m_previousVolume);
        ui->labelVolume->setText(QString("Volume: ").append(QString::number(m_previousVolume)).append("%"));
        m_isMuted = false;
        ui->pushButtonMute->setIcon(style()->standardIcon(QStyle::SP_MediaVolume));
    }
}

void MainWindow::on_pushButtonShuffle_clicked()
{
    shuffle = !shuffle;
    this->ui->pushButtonShuffle->setCheckable(true);
    this->m_playlist->setPlaybackMode(shuffle ? QMediaPlaylist::PlaybackMode::Random : QMediaPlaylist::PlaybackMode::Sequential);
    this->ui->pushButtonShuffle->setChecked(shuffle);
}

void MainWindow::on_pushButtonLoop_clicked()
{
    loop = !loop;
    this->ui->pushButtonLoop->setCheckable(true);
    this->m_playlist->setPlaybackMode(loop ? QMediaPlaylist::PlaybackMode::Loop : QMediaPlaylist::PlaybackMode::Sequential);
    this->ui->pushButtonLoop->setChecked(loop);
}

void MainWindow::on_pushButtonDel_clicked()
{
    QItemSelectionModel* selection = nullptr;
    do
    {
        selection = ui->tableViewPlaylist->selectionModel();
        QModelIndexList indexes = selection->selectedRows();
        if(selection->selectedRows().count()>0)
        {
            m_playlist_model->removeRow(indexes.first().row());
            m_playlist->removeMedia(indexes.first().row());
        }
    }while(selection->selectedRows().count());
}

void MainWindow::on_pushButtonClr_clicked()
{
    m_playlist->clear();
    m_playlist_model->clear();
    initPlaylist();
}

void MainWindow::traverseDrirectories(const QString& dirname)
{
    QDir dir = QDir(dirname);
    for(QFileInfo file : dir.entryInfoList())
    {
        QString filname = file.fileName();
        if(file.fileName() == "." || file.fileName() == "..")continue;
        if(file.isFile())
        {
            QString filename = dir.filePath(file.fileName());
            loadFileToPlaylist(filename);
        }
        if(file.isDir())
        {
            traverseDrirectories(dir.filePath(file.fileName()));
        }
     }
}

void MainWindow::on_pushButtonDir_clicked()
{
    QString dirname = QFileDialog::getExistingDirectory
            (
                this,
                "Add directory",
                "C:\\Users\\Pupa\\Music\\",
                QFileDialog::ShowDirsOnly
            );
    traverseDrirectories(dirname);
}
