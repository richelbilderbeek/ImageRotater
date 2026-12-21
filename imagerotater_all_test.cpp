// Tests all classes and dialogs, used to measure the code coverage
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QImage>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QDial>
#include <QTimer>

#include "qtimagerotatermaindialog.h"
#include "qtimagerotatermenudialog.h"
#include "imagerotatermaindialog.h"
#include "imagerotatermenudialog.h"

namespace {

int n_errors = 0;

void check(const bool condition, const std::string& description)
{
  if (!condition)
  {
    std::cerr << "Test failed: " << description << '\n';
    ++n_errors;
  }
}

const std::string source_filename = "imagerotater_test_source.png";
const std::string not_an_image_filename = "imagerotater_test_not_an_image.txt";
const std::string result_filename = "imagerotater_test_result.png";

/// An image of 10x10 pixels, with a white left half and a black right half
QImage create_source()
{
  QImage image(10, 10, QImage::Format_RGB32);
  for (int y = 0; y != 10; ++y)
  {
    for (int x = 0; x != 10; ++x)
    {
      image.setPixel(x, y, x < 5 ? qRgb(255, 255, 255) : qRgb(0, 0, 0));
    }
  }
  return image;
}

void test_main_dialog()
{
  const double pi = std::acos(-1.0);
  const QImage source = create_source();
  QImage target(source);
  ribi::ImageRotaterMainDialog::Rotate(source, target, 0.0);
  check(target.pixel(2, 5) == qRgb(255, 255, 255), "Without rotation, the left half stays white");
  ribi::ImageRotaterMainDialog::Rotate(source, target, pi);
  check(target.pixel(2, 5) == qRgb(0, 0, 0), "After half a turn, the left half is black");
  check(target.pixel(0, 0) == qRgb(0, 0, 0), "The corners are out of range and black");
  ribi::ImageRotaterMainDialog::Rotate(source, target, 0.3);
}

void test_menu_dialog()
{
  ribi::ImageRotaterMenuDialog d;
  for (const std::string arg: {"--about", "--help", "--history", "--licence", "--version"})
  {
    check(d.Execute( {"ImageRotater", arg} ) == 0, "Command-line argument " + arg);
  }
  create_source().save(source_filename.c_str());
  check(d.Execute( {"ImageRotater"} ) == 1, "Without arguments, show the help");
  check(d.Execute( {"ImageRotater", "-f", "a", "-f", "b"} ) == 1, "The same option twice");
  check(d.Execute( {"ImageRotater", "-x", "a", "-f", "b"} ) == 1, "An unknown first option");
  check(d.Execute( {"ImageRotater", "-f", "a", "-x", "b"} ) == 1, "An unknown second option");
  check(d.Execute( {"ImageRotater", "-f", "absent.png", "-r", "90"} ) == 1, "Absent file");
  check(d.Execute( {"ImageRotater", "-f", source_filename, "-r", "ninety"} ) == 1, "Invalid rotation");
  check(d.Execute( {"ImageRotater", "--filename", source_filename, "--rotation", "90"} ) == 0, "Rotate an image");
  check(d.Execute( {"ImageRotater", "-r", "45", "-f", source_filename} ) == 0, "Rotate an image, with the options swapped");
}

/// The filenames to select in the next file dialogs.
/// An empty filename cancels the file dialog
std::deque<std::string> filenames_to_select;

/// Handle every modal dialog regularly, so that a modal dialog does not block the test:
/// a file dialog selects the next filename, any other dialog is closed
void handle_modal_dialogs_regularly()
{
  QTimer * const timer = new QTimer(qApp);
  QObject::connect(timer, &QTimer::timeout, []()
    {
      QWidget * const w = QApplication::activeModalWidget();
      if (!w) return;
      QFileDialog * const file_dialog = qobject_cast<QFileDialog*>(w);
      if (file_dialog && !filenames_to_select.empty() && !filenames_to_select.front().empty())
      {
        // Type the filename, as a file dialog may not have read its folder yet
        file_dialog->findChild<QLineEdit*>("fileNameEdit")->setText(
          QDir::current().absoluteFilePath(filenames_to_select.front().c_str())
        );
        filenames_to_select.pop_front();
        static_cast<QDialog*>(file_dialog)->accept();
        return;
      }
      if (file_dialog && !filenames_to_select.empty()) filenames_to_select.pop_front();
      w->close();
    }
  );
  timer->start(100);
}

void test_qt_main_dialog()
{
  create_source().save(source_filename.c_str());
  {
    std::ofstream f(not_an_image_filename);
    f << "Not an image\n";
  }
  ribi::QtImageRotaterMainDialog d;
  d.show();
  QDial * const dial = d.findChild<QDial*>("dial_angle");
  dial->setValue(dial->maximum() / 4);
  emit dial->sliderMoved(dial->value());
  // Cancel loading, load something that is not an image, then load an image twice
  filenames_to_select = { "", not_an_image_filename, source_filename, source_filename };
  for (int i = 0; i != 4; ++i) d.findChild<QPushButton*>("button_load")->click();
  // Cancel saving, then save
  filenames_to_select = { "", result_filename };
  d.findChild<QPushButton*>("button_save")->click();
  d.findChild<QPushButton*>("button_save")->click();
  check(QFile::exists(result_filename.c_str()), "The result is saved");
  check(filenames_to_select.empty(), "All file dialogs are shown");
}

void test_qt_menu_dialog()
{
  ribi::QtImageRotaterMenuDialog d;
  d.show();
  d.findChild<QPushButton*>("button_about")->click();
  d.findChild<QPushButton*>("button_start")->click();
  check(d.isVisible(), "The menu is visible");
  d.findChild<QPushButton*>("button_quit")->click();
  check(!d.isVisible(), "Quit closes the menu");
}

} //~namespace

int main(int argc, char * argv[])
{
  QApplication app(argc, argv);
  test_menu_dialog();
  handle_modal_dialogs_regularly();
  test_main_dialog();
  test_qt_main_dialog();
  test_qt_menu_dialog();

  for (const std::string& filename: {source_filename, not_an_image_filename, result_filename})
  {
    std::remove(filename.c_str());
  }

  if (n_errors != 0)
  {
    std::cerr << n_errors << " test(s) failed\n";
    return EXIT_FAILURE;
  }
  std::cout << "All tests passed\n";
  return EXIT_SUCCESS;
}
