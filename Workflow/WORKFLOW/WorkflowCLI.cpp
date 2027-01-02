/*
 * WorkflowCLI - run a SimCenter app (quoFEM, EE-UQ, PBE, ...) from the command line
 *
 *   <app> [options] <input.json>          (<app> --help for the options)
 *   e.g.  EE_UQ -t 1200 -o run.json Examples/eeuq-0001/src/input.json
 *
 * Used by the CI (.github/workflows/build.yml in each app) to run the examples in
 * Examples/ExamplesCI.txt through the real app; run.json is then checked against
 * Examples/<ex>/out/runSave.json by SimCenterBackendApplications/test/testUQ/compareUQResults.py
 *
 * What it does (the app's main() creates it when given any arguments, before showing a window):
 *   1. --config/-c and --persist-config/-C set preferences (QSettings) for this run (-c is
 *      undone at the end). Paths to the tools can also come from the environment:
 *      SIMCENTER_PYTHON, SIMCENTER_OPENSEES, SIMCENTER_DAKOTA, SIMCENTER_BACKEND and
 *      SIMCENTER_WORKDIR override the preferences (see SimCenterPreferences.cpp)
 *   2. loads <input.json> just as File->Open does (WorkflowAppWidget::loadFile)
 *   3. presses Run (local) and waits in an event loop until the app emits sendLocalRunComplete;
 *      with -t, gives up after that many seconds
 *   4. writes the app's json, just as File->Save does, to the -o file: the input plus the
 *      results tab ("uqResults")
 *   5. returns an exit code:
 *        0  run produced results (WorkflowAppWidget::hasRunResults, default is
 *           uqResults.resultType set and not "NONE")
 *        1  no results: the input could not be loaded, or the run failed
 *        3  timeout: sendLocalRunComplete never came within -t seconds
 *        4  could not write the -o file
 *
 * What the app must provide for this to work (missing in an app = no results or a hang):
 *   - relay LocalApplication's runComplete as sendLocalRunComplete, and emit it also on the
 *     early returns of setUpForApplicationRun, or the CLI waits until the timeout
 *   - its outputToJSON must write the results widget's json into "uqResults", and its
 *     inputFromJSON/clear must load/clear it, or a good run is reported as having no results.
 *     An app without uqResults, e.g. R2D, provides its own hasRunResults instead
 */

#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <unordered_map>
#include <LocalApplication.h>
#include "WorkflowAppWidget.h"
#include "MainWindowWorkflowApp.h"
#include "WorkflowCLI.h"
#include "Utils/FileOperations.h"

#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QTranslator>
#include <QEventLoop>
#include <QApplication>
#include <QSettings>
#include <QTextStream>
#include <QTimer>
#include <QFile>
#include <QJsonDocument>

// Replicate qDebug() behavior with standard terminal streams.
// The " \b" string quiets zero-length format string warnings.
QTextStream qstderr(stderr);
QTextStream qstdout(stdout);
#define qStdErr(...) (fprintf(stderr, " \b" __VA_ARGS__), qstderr)
#define qStdOut(...) (fprintf(stdout, " \b" __VA_ARGS__), qstdout)


static void print_help(const char* app_name);
WorkflowCLI::WorkflowCLI(MainWindowWorkflowApp *w, WorkflowAppWidget *input)
  : window(w), inputApp(input)
{

}

WorkflowCLI::~WorkflowCLI()
{

}

/* static void
configureSimCenterApps(int argc, char **argv); */

int WorkflowCLI::parseAndRun(int argc, char **argv)
{
  int res = 0;
  int current_arg = 0;
  
  if (argc == 2 && strcmp(argv[1], "--help") == 0) {
    print_help(argv[0]);
    exit(0);
  }
  current_arg = configureSimCenterApps(argc, argv);
  if (current_arg < argc) {
    qStdErr("Running file '%s'\n", argv[current_arg]);
    QString inputFile(argv[current_arg]);
    if (inputApp->loadFile(inputFile) < 0) {
      qStdErr("ERROR: could not load '%s'\n", argv[current_arg]);
      return 1;
    }
    res  = runLocal();

  } else if (reset_config)
    resetConfiguration();

  // qStdErr("status = %d\n", res);
  
  return res;
}

int
WorkflowCLI::runLocal(void)
{
    QEventLoop loop;
    QObject::connect(inputApp, &WorkflowAppWidget::sendLocalRunComplete, window, &MainWindowWorkflowApp::onExitButtonClicked);
    if (reset_config)
      QObject::connect(inputApp, &WorkflowAppWidget::sendLocalRunComplete, [=](void){this->resetConfiguration();});
    QObject::connect(inputApp, &WorkflowAppWidget::sendLocalRunComplete, &loop, &QEventLoop::quit);

    // a run that fails while being set up completes before the loop starts, quit has no effect then
    bool completed = false;
    QObject::connect(inputApp, &WorkflowAppWidget::sendLocalRunComplete, &loop, [&completed]() { completed = true; });

    // safety net: some failures may never send sendLocalRunComplete
    if (timeoutSeconds > 0)
      QTimer::singleShot(timeoutSeconds*1000, &loop, [&loop]() { loop.exit(2); });

    window->onRunButtonClicked();

    //
    // the backend runs as a separate process; when it finishes LocalApplication emits
    // processResults (results widget reads the output files) and then runComplete,
    // which the app relays as sendLocalRunComplete and that quits this loop .. so once
    // exec() returns the results are in the app and can be written out
    //

    int loopStatus = completed ? 0 : loop.exec();
    if (loopStatus == 2) {
      qStdErr("ERROR: run did not complete within %d seconds\n", timeoutSeconds);
      return 3;
    }

    QJsonObject json;
    inputApp->outputToJSON(json);

    if (!outputFile.isEmpty()) {
      QFile file(outputFile);
      if (!file.open(QFile::WriteOnly | QFile::Text)) {
        qStdErr("ERROR: could not write output file '%s'\n", outputFile.toUtf8().data());
        return 4;
      }
      file.write(SCUtils::toJson(json));
      file.close();
      qStdErr("Results written to '%s'\n", outputFile.toUtf8().data());
    }

    //
    // a failed run still completes, so success is judged on the results the app holds
    //

    if (!inputApp->hasRunResults(json)) {
      qStdErr("ERROR: run completed with no results\n");
      return 1;
    }
    QString resultType = json["uqResults"].toObject()["resultType"].toString();
    qStdErr("Run completed, results: %s\n", resultType.isEmpty() ? "yes" : resultType.toUtf8().data());
    return 0;
}

void
WorkflowCLI::resetConfiguration(void) {
    QSettings settingsCommon("SimCenter", "Common");
    QSettings settingsApp("SimCenter", QCoreApplication::applicationName());

    for (const auto &item : app_options) {
        const std::string key = item.first;
        if (app_options[key] && app_options[key]->isValid()) {
            settingsApp.setValue(QString::fromStdString(key), *app_options[key]);
        }
    }
    for (const auto &item : common_options) {
        const std::string key = item.first;
        if (common_options[key] && common_options[key]->isValid()) {
            settingsCommon.setValue(QString::fromStdString(key), *common_options[key]);
        }
    }
}

int
WorkflowCLI::configureSimCenterApps(int argc, char **argv) {
    QSettings settingsCommon("SimCenter", "Common");
    QSettings settingsApp("SimCenter", QCoreApplication::applicationName());

    // Count consumed arguments
    int used_count = 1; 

    for (int i = 1; i < argc; i++){
      if (strcmp(argv[i], "--config") == 0 ||
          strcmp(argv[i], "-c") == 0 ||
          strcmp(argv[i], "--persist-config") == 0 ||
          strcmp(argv[i], "-C") == 0 ) {

        if (strcmp(argv[i], "--persist-config") == 0 ||
            strcmp(argv[i], "-C") == 0 ) {
          reset_config = false;
        }
        used_count ++;

        if ((argc > i + 1) && (argv[i + 1][0] != '-')) {
          used_count ++;
          char *tokptr = argv[++i];

#ifdef Q_OS_WIN
          char *key = strtok_s(tokptr, "=", &tokptr);
          QString val = QString(strtok_s(tokptr, "=", &tokptr));
#else
          char *key = strtok_r(tokptr, "=", &tokptr);
          QString val = QString(strtok_r(tokptr, "=", &tokptr));
#endif

          if (!val.isEmpty()) {
            // 
            // --config KEY=VALUE ; set KEY with VALUE
            //
            if (app_options.find(key) != app_options.end()) {
              // Store current value to reset later
              app_options[key] = new QVariant(settingsApp.value(key));
              // qStdErr("%s: %s -> %s\n", key, app_options[key]->toString().toUtf8().data(), val);
              settingsApp.setValue(key, val);

              if (strcmp(key, "appDir") == 0)
                settingsApp.setValue("customAppDir", true);

            } else if (app_options.find(key) != app_options.end()) {
              // Store current value to reset later
              common_options[key] = new QVariant(settingsCommon.value(key));
              settingsCommon.setValue("pythonExePath", val);

            } else {
              qStdErr("ERROR: Unknown configuration key '%s'\n", key);
              exit(-1);
            }

          } else {
            // --config VAR ; print out var
              qStdOut() << key << ": " << settingsCommon.value(key,settingsApp.value(key, "Key unknown")).toString().toUtf8().data() << "\n";
          }

        } else {
            // --config ; print out all key/value pairs
            qStdOut() << "Application Settings:\n";
            for (const auto&k : settingsApp.allKeys()) {
              const char* svalue = settingsApp.value(k, "None").toString().toUtf8().data();
              qStdOut() << "\t" << k.toUtf8().data() << ": " << svalue << "\n";
            }
            qStdOut() << "SimCenter Common Settings:\n";
            for (const auto&k : settingsCommon.allKeys()) {
              const char* svalue = settingsApp.value(k, "None").toString().toUtf8().data();
              qStdOut() << "\t" << k.toUtf8().data() << ": " << svalue << "\n";
            }
        }
 
      } else if (strcmp(argv[i], "--output") == 0 || strcmp(argv[i], "-o") == 0) {
          if (i + 1 >= argc) {
            qStdErr("ERROR: %s needs a file name\n", argv[i]);
            exit(-1);
          }
          outputFile = QString(argv[++i]);
          used_count += 2;

      } else if (strcmp(argv[i], "--timeout") == 0 || strcmp(argv[i], "-t") == 0) {
          if (i + 1 >= argc || atoi(argv[i+1]) <= 0) {
            qStdErr("ERROR: %s needs a number of seconds\n", argv[i]);
            exit(-1);
          }
          timeoutSeconds = atoi(argv[++i]);
          used_count += 2;

      } else if (argv[i][0] == '-') {
          qStdErr("ERROR: Unknown key '%s'\n", argv[i]);
          exit(-1);
      }

    }
    return used_count;
}

static void print_help(const char* app_name) {
  static const char *options = R"EOF(
Options
--config/-c          [<key>=<value>]    Set config value for <key> to <value> 
                                        for current run.
--persist-config/-C   <key>=<value>     Set config value for <key> to <value>, 
                                        and store changes for app.
--output/-o           <file.json>       After the run write the app's input and
                                        results (uqResults) to <file.json>, as
                                        File->Save does.
--timeout/-t          <seconds>         Stop waiting for the run after <seconds>.

Exit code: 0 run produced results, 1 no results (load or run failed),
           3 timeout, 4 could not write output file.

Examples

  ./quoFEM -c appDir=~/simcenter/SimCenterBackendApplications/ Examples/qfem-0001/src/input.json

)EOF";

  qStdOut("usage: %s [options] <input.json>\n%s", app_name, options);
}

