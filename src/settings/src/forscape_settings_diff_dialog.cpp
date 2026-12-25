#include "forscape_settings_diff_dialog.h"
#include "ui_forscape_settings_diff_dialog.h"

#include "forscape_settings_diff.h"
#include "forscape_settings_diff_dialog_codegen.cpp"

namespace Forscape {

SettingsDiffDialog* SettingsDiffDialog::instance = nullptr;

SettingsDiff SettingsDiffDialog::execute(const SettingsDiff& diff) {
    static std::vector<SettingsDiff*> update_chain;
    for(SettingsDiff* prev = diff.prev; prev != nullptr; prev = prev->prev){
        // Confirm this isn't a cycle
        assert(std::find(update_chain.cbegin(), update_chain.cend(), prev) == update_chain.cend());

        update_chain.push_back(prev);
    }

    Settings inherited = Settings::getDefaults();
    while(!update_chain.empty()){
        inherited.applyDiff(*update_chain.back());
        update_chain.pop_back();
    }

    SettingsDiffDialog& dialog = getDialog();
    dialog.updatePalette();
    dialog.updateInherited(inherited);
    dialog.updateDiff(diff);
    dialog.updateLayout();

    const auto user_response = dialog.QDialog::exec();
    if(user_response != QDialog::Accepted) return diff;

    SettingsDiff chosen;
    for(size_t i = 0; i < dialog.rows.size(); i++){
        const auto row = dialog.rows[i];
        const auto index = row.box->currentIndex();
        if(index != 0) chosen.updates.push_back({i, option_local_to_global[i][index-1]});
    }

    return chosen;
}

SettingsDiffDialog& SettingsDiffDialog::getDialog() {
    if(instance == nullptr) instance = new SettingsDiffDialog;
    return *instance;
}

SettingsDiffDialog::~SettingsDiffDialog() {
    delete ui;
}

void SettingsDiffDialog::updateDiff(const SettingsDiff& diff) {
    for(const auto& row : rows) row.box->setCurrentIndex(0);

    for(const auto entry : diff.updates){
        const auto& row = rows[entry.first];
        row.box->setCurrentIndex(1 + optionGlobalToLocal(entry.first, entry.second));
    }

    for(const auto& row : rows) {
        row.box->setToolTip(row.box->itemData(row.box->currentIndex(), Qt::ItemDataRole::ToolTipRole).toString());

        QPalette pal = row.box->palette();

        const QColor background = row.box->itemData(row.box->currentIndex(), Qt::ItemDataRole::BackgroundRole).value<QColor>();
        pal.setColor(QPalette::ColorRole::Button, background);

        const QColor foreground = row.box->itemData(row.box->currentIndex(), Qt::ItemDataRole::ForegroundRole).value<QColor>();
        pal.setColor(QPalette::ColorRole::ButtonText, foreground);

        row.box->setPalette(pal);
    }
}

void SettingsDiffDialog::updateLayout() {
    size_t index = 0;
    ui->inheritedFormLayout->insertRow(index++, ui->overriddenLabel);
    for(const auto& row : rows){
        if(row.box->isHidden() || row.box->currentIndex() == 0) continue;
        ui->inheritedFormLayout->insertRow(index++, row.label, row.box);
    }
    const size_t num_overridden = (index - 1);
    ui->overriddenLabel->setVisible(num_overridden != 0);
    ui->inheritedFormLayout->insertRow(index++, ui->inheritedLabel);
    for(const auto& row : rows){
        if(row.box->isHidden() || row.box->currentIndex() != 0) continue;
        ui->inheritedFormLayout->insertRow(index++, row.label, row.box);
    }
    const size_t num_inherited = (index - 2 - num_overridden);
    ui->inheritedLabel->setVisible(num_inherited != 0);
}

void SettingsDiffDialog::updateChosenSetting() {
    QComboBox* combo_box = reinterpret_cast<QComboBox*>(sender());
    const auto current_index = combo_box->currentIndex();

    combo_box->setToolTip(combo_box->itemData(current_index, Qt::ItemDataRole::ToolTipRole).toString());

    QPalette pal = combo_box->palette();

    const QColor background = combo_box->itemData(current_index, Qt::ItemDataRole::BackgroundRole).value<QColor>();
    pal.setColor(QPalette::ColorRole::Button, background);

    const QColor foreground = combo_box->itemData(current_index, Qt::ItemDataRole::ForegroundRole).value<QColor>();
    pal.setColor(QPalette::ColorRole::ButtonText, foreground);

    combo_box->setPalette(pal);

    updateLayout();
}

void SettingsDiffDialog::updateFilters() {
    for(const auto& row : rows){
        row.box->setVisible(true);
        row.label->setVisible(true);
    }

    const QString search_term = ui->filterEdit->text();
    if(!search_term.isEmpty()){
        for(const auto& row : rows){
            const bool contains_term = row.label->text().contains(search_term, Qt::CaseInsensitive);
            row.box->setVisible(contains_term);
            row.label->setVisible(contains_term);
        }
    }

    for(size_t i = 0; i < filters.size(); i++){
        const QCheckBox* filter = filters[i];
        if(!filter->isChecked()) continue;

        for(const auto& row : rows){
            const bool contains_category = row.categories.cend() !=
                std::find(row.categories.cbegin(), row.categories.cend(), i);
            if(contains_category) continue;
            row.box->setVisible(false);
            row.label->setVisible(false);
        }
    }

    updateLayout();
}

}  // namespace Forscape
