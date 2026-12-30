#include "searchdialog.h"
#include "ui_searchdialog.h"

#include "mainwindow.h"
#include <forscape_serial.h>
#include <forscape_unicode.h>
#include <typeset_editor.h>
#include <typeset_markerlink.h>
#include <typeset_model.h>
#include <typeset_phrase.h>
#include <typeset_text.h>
#include <qt_compatability.h>
#include <QBitArray>

#include <typeset_line.h>

#ifndef NDEBUG
#include <iostream>
#endif

// EVENTUALLY: use typeset widgets for the Find and Replace text boxes

#define SEARCH_SETTINGS "search_pref"
enum Setting {
    CaseSensitive,
    WordOnly,
    InSelection,
};

SearchDialog::SearchDialog(QWidget* parent, Typeset::Editor* in, QSettings& settings) :
    QDialog(parent, Qt::WindowSystemMenuHint), ui(new Ui::SearchDialog), in(in), hits(in->highlighted_words) {
    ui->setupUi(this);
    setWindowFlag(Qt::WindowCloseButtonHint);

    if(settings.contains(SEARCH_SETTINGS)){
        auto saved = settings.value(SEARCH_SETTINGS).toBitArray();
        ui->caseBox->setChecked(saved[CaseSensitive]);
        ui->wordBox->setChecked(saved[WordOnly]);
        ui->selectionBox->setChecked(saved[InSelection]);
    }

    setWindowTitle("Search / Replace");
    setSizePolicy(QSizePolicy::Policy::Preferred, QSizePolicy::Policy::Minimum);
    resize(width(), 1);

    ui->findNextButton->setShortcut(QKeySequence(Qt::ALT|Qt::Key_Right));
    ui->findPrevButton->setShortcut(QKeySequence(Qt::ALT|Qt::Key_Left));
}

SearchDialog::~SearchDialog(){
    delete ui;
}

void SearchDialog::setWord(QString fill_word){
    ui->findEdit->setText(fill_word);
    ui->findEdit->setFocus();
    populateHits();
}

void SearchDialog::findAll(QString fill_word) {
    ui->findEdit->setText(fill_word);
    on_findAllButton_clicked();
}

void SearchDialog::updateSelection(){
    sel = in->getController().selection();
    in->search_selection = sel;
    bool has_sel = !sel.isEmpty();
    ui->selectionBox->setVisible(has_sel);
    ui->selectionOnlyLabel->setVisible(has_sel);
}

void SearchDialog::saveSettings(QSettings& settings) const {
    QBitArray to_save(3);
    to_save[CaseSensitive] = ui->caseBox->isChecked();
    to_save[WordOnly] = ui->wordBox->isChecked();
    to_save[InSelection] = ui->selectionBox->isChecked();
    settings.setValue(SEARCH_SETTINGS, to_save);
}

void SearchDialog::setReplaceActive() {
    ui->replaceEdit->setFocus();
}

bool SearchDialog::caseSensitiveActive() const noexcept {
    return ui->caseBox->isChecked();
}

bool SearchDialog::wholeWordActive() const noexcept {
    return ui->wordBox->isChecked();
}

void SearchDialog::setStatusTip(QString tip) {
    ui->infoLabel->setText(tip);
}

void SearchDialog::on_closeButton_clicked(){
    accept();
}

void SearchDialog::on_findNextButton_clicked(){
    if(ui->findEdit->text().isEmpty()) ui->infoLabel->setText("No input");
    else goToNext();
}

void SearchDialog::on_findPrevButton_clicked(){
    if(ui->findEdit->text().isEmpty()) ui->infoLabel->setText("No input");
    else goToPrev();
}

void SearchDialog::on_replaceButton_clicked(){
    if(ui->findEdit->text().isEmpty()) ui->infoLabel->setText("No input");
    else if(ui->findEdit->text() == ui->replaceEdit->text()) ui->infoLabel->setText("No change");
    else if(!hits.empty()) replace(replaceStr());
}

void SearchDialog::populateHits(){
    populateHits(searchStr());
}

bool SearchDialog::event(QEvent* event){
    if(event->type() == QEvent::WindowActivate) populateHits();
    return QDialog::event(event);
}

void SearchDialog::closeEvent(QCloseEvent*){
    in->search_selection.left = in->search_selection.right;
    hide();
}

void SearchDialog::populateHits(const std::string& str){
    hits.clear();
    in->getController().deselect();
    if(!str.empty()){
        bool use_sel = ui->selectionBox->isVisible() && ui->selectionBox->isChecked();
        bool use_case = ui->caseBox->isChecked();
        bool word = ui->wordBox->isChecked();
        Typeset::Model& m = *in->getModel();

        if(use_sel) sel.search(str, hits, use_case, word);
        else m.search(str, hits, use_case, word);

        index = 0;
        if(!hits.empty() && hasFocus()){
            in->getController() = hits[index];
        }
    }

    updateInfo();
    in->updateWithoutSignal();
}

void SearchDialog::replace(const std::string& str){
    assert(isValidSerial(str));

    if(index >= hits.size()) index = 0;

    in->getController() = hits[index];
    in->getController().insertText(str);

    size_t backup = index-1;
    in->fullUpdate();
    populateHits(); //Repopulate instead of erase because maybe substitution causes hits
    index = backup;
    goToNext();
}

void SearchDialog::replaceAll(const std::string& str){
    assert(isValidSerial(str));

    std::reverse(hits.begin(), hits.end());
    in->replaceAll(hits, str);
    populateHits();
}

void SearchDialog::updateInfo(){
    ui->infoLabel->setText(
        ui->findEdit->text().isEmpty() ?
        "" :
        hits.empty() ?
        "No hits" :
        QString::number(index+1) + " / " + QString::number(hits.size())
    );
}

void SearchDialog::on_findEdit_textChanged(const QString&){
    populateHits();
}

void SearchDialog::on_replaceEdit_textChanged(const QString&) {
    const std::string str = replaceStr();
    QPalette pal = palette();

    if(isIllFormedUtf8(str)){
        ui->infoLabel->setText("Replacement\nnot valid\nUTF-8");
        ui->replaceButton->setEnabled(false);
        ui->replaceAllButton->setEnabled(false);
        pal.setColor(QPalette::Text, Qt::red);
        pal.setColor(QPalette::WindowText, Qt::darkRed);
    }else if(!isValidSerial(str)){
        ui->infoLabel->setText("Replacement\nnot valid\nForscape\nencoding");
        ui->replaceButton->setEnabled(false);
        ui->replaceAllButton->setEnabled(false);
        pal.setColor(QPalette::Text, Qt::red);
        pal.setColor(QPalette::WindowText, Qt::darkRed);
    }else{
        updateInfo();
        ui->replaceButton->setEnabled(true);
        ui->replaceAllButton->setEnabled(true);
    }

    ui->replaceEdit->setPalette(pal);
    ui->infoLabel->setPalette(pal);
}

void SearchDialog::on_replaceAllButton_clicked(){
    if(ui->findEdit->text().isEmpty()) ui->infoLabel->setText("No input");
    else if(ui->findEdit->text() == ui->replaceEdit->text()) ui->infoLabel->setText("No change");
    else replaceAll(replaceStr());
}

void SearchDialog::on_findAllButton_clicked(){
    const std::string search_str = searchStr();

    if(search_str.empty()) ui->infoLabel->setText("No input");
    else emit findAllRequested(search_str);
}

void SearchDialog::on_findInProjectButton_clicked(){
    const std::string search_str = searchStr();

    if(search_str.empty()) ui->infoLabel->setText("No input");
    else emit findInProjectRequested(search_str);
}

void SearchDialog::on_replaceInProjectButton_clicked(){
    const std::string search_str = searchStr();

    if(search_str.empty()) ui->infoLabel->setText("No input");
    else if(ui->findEdit->text() == ui->replaceEdit->text()) ui->infoLabel->setText("No change");
    else emit replaceInProjectRequested(search_str, replaceStr());
}

std::string SearchDialog::searchStr() const {
    return toCppString(ui->findEdit->text());
}

std::string SearchDialog::replaceStr() const {
    return toCppString(ui->replaceEdit->text());
}

void SearchDialog::goToNext(){
    if(!hits.empty()){
        if(++index >= hits.size()) index = 0;
        updateInfo();
        in->getController() = hits[index];
        in->updateWithoutSignal();
    }
}

void SearchDialog::goToPrev(){
    if(!hits.empty()){
        if(index-- == 0) index = hits.size()-1;
        updateInfo();
        in->getController() = hits[index];
        in->updateWithoutSignal();
    }
}

void SearchDialog::on_caseBox_stateChanged(int){
    populateHits();
}

void SearchDialog::on_wordBox_stateChanged(int){
    populateHits();
}

void SearchDialog::on_selectionBox_stateChanged(int){
    populateHits();
}
