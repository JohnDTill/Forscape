function Controller()
{
    try {
        installer.setMessageBoxAutomaticAnswer("OverwriteTargetDirectory", QMessageBox.Yes);
    } catch (e) {
        print(e);
    }
}
