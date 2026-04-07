import sys
import os
from datetime import datetime
from PyQt5.QtWidgets import (
    QApplication, QMainWindow, QWidget, QVBoxLayout, QHBoxLayout,
    QPushButton, QLabel, QSpinBox, QComboBox, QFileDialog, QRubberBand,
    QScrollArea, QTabWidget, QMenu, QMessageBox, QListWidget, QListWidgetItem,
    QDialog, QSizePolicy
)
from PyQt5.QtCore import Qt, QTimer, QRect, QPoint, QSize, QFileSystemWatcher
from PyQt5.QtGui import QPixmap, QIcon, QCursor
import subprocess


class SelectieOverlay(QWidget):
    def __init__(self, callback):
        super().__init__()
        self.callback = callback
        self.origin = QPoint()
        self.rubber_band = QRubberBand(QRubberBand.Rectangle, self)
        self.setWindowFlags(Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool)
        self.setAttribute(Qt.WA_TranslucentBackground)
        self.setCursor(Qt.CrossCursor)
        self.setGeometry(QApplication.primaryScreen().geometry())
        self.showFullScreen()

    def mousePressEvent(self, event):
        self.origin = event.pos()
        self.rubber_band.setGeometry(QRect(self.origin, QSize()))
        self.rubber_band.show()

    def mouseMoveEvent(self, event):
        self.rubber_band.setGeometry(QRect(self.origin, event.pos()).normalized())

    def mouseReleaseEvent(self, event):
        rect = QRect(self.origin, event.pos()).normalized()
        self.rubber_band.hide()
        self.close()
        if rect.width() > 10 and rect.height() > 10:
            self.callback(rect)

    def keyPressEvent(self, event):
        if event.key() == Qt.Key_Escape:
            self.close()


class FotoViewer(QDialog):
    def __init__(self, pad):
        super().__init__()
        self.setWindowTitle(os.path.basename(pad))
        self.setMinimumSize(800, 600)
        layout = QVBoxLayout(self)
        label = QLabel()
        label.setAlignment(Qt.AlignCenter)
        pixmap = QPixmap(pad)
        geo = QApplication.primaryScreen().availableGeometry()
        geschaald = pixmap.scaled(geo.width() - 100, geo.height() - 100,
                                  Qt.KeepAspectRatio, Qt.SmoothTransformation)
        label.setPixmap(geschaald)
        scroll = QScrollArea()
        scroll.setWidget(label)
        scroll.setWidgetResizable(True)
        layout.addWidget(scroll)
        sluit = QPushButton("Sluiten")
        sluit.clicked.connect(self.close)
        layout.addWidget(sluit)


class GalerieWidget(QWidget):
    def __init__(self, opslag_map):
        super().__init__()
        self.opslag_map = opslag_map

        layout = QVBoxLayout(self)
        layout.setContentsMargins(5, 5, 5, 5)
        layout.setSpacing(5)

        vernieuwen = QPushButton("Vernieuwen")
        vernieuwen.clicked.connect(self.laad_galerij)
        layout.addWidget(vernieuwen)

        self.lijst = QListWidget()
        self.lijst.setViewMode(QListWidget.IconMode)
        self.lijst.setIconSize(QSize(120, 90))
        self.lijst.setGridSize(QSize(135, 115))
        self.lijst.setResizeMode(QListWidget.Adjust)
        self.lijst.setMovement(QListWidget.Static)
        self.lijst.setSpacing(4)
        self.lijst.setContextMenuPolicy(Qt.CustomContextMenu)
        self.lijst.customContextMenuRequested.connect(self._context_menu)
        self.lijst.itemClicked.connect(self._kopieer)
        self.lijst.itemDoubleClicked.connect(self._open_groot)
        layout.addWidget(self.lijst)

        self.info = QLabel("Klik = kopiëren  |  Dubbelklik = openen")
        self.info.setStyleSheet("color: gray; font-size: 10px;")
        self.info.setAlignment(Qt.AlignCenter)
        layout.addWidget(self.info)

        self.laad_galerij()

        self.watcher = QFileSystemWatcher([opslag_map])
        self.watcher.directoryChanged.connect(self.laad_galerij)

    def laad_galerij(self):
        self.lijst.clear()
        try:
            bestanden = sorted(
                [f for f in os.listdir(self.opslag_map)
                 if f.lower().endswith((".png", ".jpg", ".jpeg"))],
                key=lambda f: os.path.getmtime(os.path.join(self.opslag_map, f)),
                reverse=True
            )
        except Exception:
            return

        for naam in bestanden:
            pad = os.path.join(self.opslag_map, naam)
            pixmap = QPixmap(pad)
            if pixmap.isNull():
                continue
            icon = QIcon(pixmap.scaled(120, 90, Qt.KeepAspectRatio, Qt.SmoothTransformation))
            item = QListWidgetItem(icon, naam)
            item.setData(Qt.UserRole, pad)
            ts = datetime.fromtimestamp(os.path.getmtime(pad)).strftime("%d-%m-%Y %H:%M")
            item.setToolTip(f"{naam}\n{ts}")
            self.lijst.addItem(item)

        aantal = self.lijst.count()
        self.info.setText(
            f"{aantal} screenshot(s)  |  Klik = kopiëren  |  Dubbelklik = openen"
        )

    def _kopieer(self, item):
        pad = item.data(Qt.UserRole)
        QApplication.clipboard().setPixmap(QPixmap(pad))
        self.info.setText(f"Gekopieerd: {os.path.basename(pad)}")
        QTimer.singleShot(2000, lambda: self.info.setText(
            f"{self.lijst.count()} screenshot(s)  |  Klik = kopiëren  |  Dubbelklik = openen"
        ))

    def _open_groot(self, item):
        viewer = FotoViewer(item.data(Qt.UserRole))
        viewer.exec_()

    def _context_menu(self, pos):
        item = self.lijst.itemAt(pos)
        if not item:
            return
        pad = item.data(Qt.UserRole)
        menu = QMenu(self)
        open_act = menu.addAction("Openen")
        kopieer_act = menu.addAction("Kopieer naar klembord")
        menu.addSeparator()
        verwijder_act = menu.addAction("Verwijderen")
        actie = menu.exec_(QCursor.pos())
        if actie == open_act:
            FotoViewer(pad).exec_()
        elif actie == kopieer_act:
            QApplication.clipboard().setPixmap(QPixmap(pad))
        elif actie == verwijder_act:
            if QMessageBox.question(
                self, "Verwijderen",
                f"Wil je '{os.path.basename(pad)}' verwijderen?",
                QMessageBox.Yes | QMessageBox.No
            ) == QMessageBox.Yes:
                os.remove(pad)
                self.laad_galerij()


class ScreenshotTool(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("Screenshot Tool")
        self.setMinimumSize(580, 520)
        self.opslag_map = os.path.expanduser("~/Pictures/Screenshots")
        os.makedirs(self.opslag_map, exist_ok=True)
        self._build_ui()

    def _build_ui(self):
        central = QWidget()
        self.setCentralWidget(central)
        hoofd = QVBoxLayout(central)
        hoofd.setContentsMargins(0, 0, 0, 0)

        self.tabs = QTabWidget()
        hoofd.addWidget(self.tabs)

        # Tab 1: Maak screenshot
        maak = QWidget()
        lay = QVBoxLayout(maak)
        lay.setSpacing(10)
        lay.setContentsMargins(20, 20, 20, 20)

        r1 = QHBoxLayout()
        r1.addWidget(QLabel("Modus:"))
        self.modus_box = QComboBox()
        self.modus_box.addItems(["Volledig scherm", "Regio selecteren", "Venster"])
        r1.addWidget(self.modus_box)
        lay.addLayout(r1)

        r2 = QHBoxLayout()
        r2.addWidget(QLabel("Vertraging (sec):"))
        self.vertraging_spin = QSpinBox()
        self.vertraging_spin.setRange(0, 30)
        r2.addWidget(self.vertraging_spin)
        lay.addLayout(r2)

        r3 = QHBoxLayout()
        self.map_label = QLabel(self.opslag_map)
        self.map_label.setWordWrap(True)
        self.map_label.setStyleSheet("font-size: 10px; color: gray;")
        map_knop = QPushButton("Map...")
        map_knop.setFixedWidth(60)
        map_knop.clicked.connect(self._kies_map)
        r3.addWidget(self.map_label)
        r3.addWidget(map_knop)
        lay.addLayout(r3)

        self.btn = QPushButton("Maak Screenshot")
        self.btn.setFixedHeight(44)
        self.btn.setStyleSheet("font-size: 14px; font-weight: bold;")
        self.btn.clicked.connect(self._start_screenshot)
        lay.addWidget(self.btn)

        self.status = QLabel("Klaar")
        self.status.setAlignment(Qt.AlignCenter)
        self.status.setStyleSheet("color: green; font-size: 11px;")
        lay.addWidget(self.status)

        self.preview = QLabel()
        self.preview.setFixedHeight(130)
        self.preview.setAlignment(Qt.AlignCenter)
        self.preview.setStyleSheet("border: 1px solid #ccc; background: #f5f5f5;")
        lay.addWidget(self.preview)

        lay.addStretch()
        self.tabs.addTab(maak, "Maak Screenshot")

        # Tab 2: Galerij
        self.galerij = GalerieWidget(self.opslag_map)
        self.tabs.addTab(self.galerij, "Galerij")

    def _kies_map(self):
        m = QFileDialog.getExistingDirectory(self, "Kies map", self.opslag_map)
        if m:
            self.opslag_map = m
            self.map_label.setText(m)

    def _start_screenshot(self):
        vertraging = self.vertraging_spin.value()
        modus = self.modus_box.currentIndex()
        if vertraging > 0:
            self.status.setText(f"Screenshot over {vertraging}s...")
            self.status.setStyleSheet("color: orange; font-size: 11px;")
        if modus == 1:
            self.hide()
            QTimer.singleShot(200, self._open_regio_selectie)
        else:
            QTimer.singleShot(vertraging * 1000, self._maak_screenshot)

    def _open_regio_selectie(self):
        self.overlay = SelectieOverlay(self._maak_regio_screenshot)

    def _maak_regio_screenshot(self, rect):
        QTimer.singleShot(self.vertraging_spin.value() * 1000,
                          lambda: self._screenshot_regio(rect))

    def _screenshot_regio(self, rect):
        pad = self._bestandsnaam()
        env = {**os.environ, "WAYLAND_DISPLAY": "wayland-0"}
        gebied = f"{rect.x()},{rect.y()} {rect.width()}x{rect.height()}"
        try:
            subprocess.run(["grim", "-g", gebied, pad], check=True, env=env)
            self._na_opslaan(pad)
        except Exception as e:
            self.status.setText(f"Fout: {e}")
            self.status.setStyleSheet("color: red; font-size: 11px;")
        self.show()

    def _maak_screenshot(self):
        modus = self.modus_box.currentIndex()
        self.hide()
        if modus == 0:
            QTimer.singleShot(300, self._scrot_volledig)
        elif modus == 2:
            QTimer.singleShot(300, self._scrot_venster)

    def _scrot_volledig(self):
        pad = self._bestandsnaam()
        env = {**os.environ, "WAYLAND_DISPLAY": "wayland-0"}
        try:
            subprocess.run(["grim", pad], check=True, env=env)
            self._na_opslaan(pad)
        except Exception as e:
            self.status.setText(f"Fout: {e}")
            self.status.setStyleSheet("color: red; font-size: 11px;")
        self.show()

    def _scrot_venster(self):
        # Wayland heeft geen actief-venster capture, gebruik volledig scherm
        self._scrot_volledig()

    def _bestandsnaam(self):
        ts = datetime.now().strftime("%Y-%m-%d_%H-%M-%S")
        return os.path.join(self.opslag_map, f"screenshot_{ts}.png")

    def _na_opslaan(self, pad):
        pixmap = QPixmap(pad)
        klein = pixmap.scaled(self.preview.width(), self.preview.height(),
                              Qt.KeepAspectRatio, Qt.SmoothTransformation)
        self.preview.setPixmap(klein)
        self.status.setText(f"Opgeslagen: {os.path.basename(pad)}")
        self.status.setStyleSheet("color: green; font-size: 11px;")
        self.galerij.laad_galerij()
        self.tabs.setCurrentIndex(1)


if __name__ == "__main__":
    app = QApplication(sys.argv)
    venster = ScreenshotTool()
    venster.show()
    sys.exit(app.exec_())
