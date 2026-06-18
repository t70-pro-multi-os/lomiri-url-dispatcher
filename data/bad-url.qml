/*
 * Copyright © 2015 Canonical Ltd.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; version 3.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

import QtQuick 2.0
import Lomiri.Components 1.0
import Lomiri.Components.Popups 1.0

MainView {
	applicationName: "com.lomiri.url-dispatcher.bad-url-prompt"
	automaticOrientation: true
	backgroundColor: "transparent"
	anchors.fill: parent

	Component {
		id: dialog

		Dialog {
			title: i18n.tr("Unrecognized Address")
			text: i18n.tr("Cannot open “%1” addresses.").arg(Qt.application.arguments[2].split(':')[0])

			Button {
				text: i18n.tr("OK")
				color: LomiriColors.orange
				onClicked: Qt.quit()
			}
		}
	}

	Component.onCompleted: {
		i18n.domain = "lomiri-url-dispatcher"
		PopupUtils.open(dialog)
	}
}
