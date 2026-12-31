function Controller()
{
    if (!installer.isInstaller())
        return;

    try {
        installer.setMessageBoxAutomaticAnswer("OverwriteTargetDirectory", QMessageBox.Yes);

        var targetDir = installer.value("TargetDir");
        var maintTool = targetDir + "/maintenancetool.exe";
        if (installer.fileExists(maintTool)) {
            var reply = QMessageBox.question(
                "upgradeExisting",
                "Upgrade Forscape",
                "An existing installation of Forscape was found in:\n" + targetDir +
                "\n\nRemove the previous version and continue installing?",
                QMessageBox.Yes | QMessageBox.No,
                QMessageBox.Yes);
            if (reply === QMessageBox.Yes) {
                installer.execute(maintTool, ["purge", "--confirm-command"]);
            }
        }
    } catch (e) {
        print(e);
    }
}
