VERBOSE=1
LOG_DATE_FORMAT=1

. ${BLIB_HOME}/blib.sh

function get_files() {
	SOURCE=${1}
	TARGET=${2}
	EXTENSION=${3}
	count=0
	while read file; do
		subFolder="${file%/*}"
		subFolder="${subFolder##*/}"
		targetFolder="${TARGET}/${subFolder}/_original/"
		copyOrSkip=""
		if [ ! -f "${targetFolder}/${file}" ]; then
			copyOrSkip="\033[38;5;118m*\033[0m"
			cp "${file}" ${targetFolder}
		fi
		echo -e "${file} --> ${targetFolder} ${copyOrSkip}"
		count=$((count+1))
	done < <(find "${SOURCE}" -follow -mindepth 1 -maxdepth 2 -type f -name "*.${EXTENSION}" | sort)
}

function get_folders() {
	MAIN_FOLDER=${1}
	TARGET_FOLDER=${2}
	FILE_EXTENSION=${3}
	while read folder; do
		echo "${folder}"
		get_files "${folder}" "${TARGET_FOLDER}" "${FILE_EXTENSION}"
	done < <(find "${MAIN_FOLDER}" -follow -mindepth 1 -maxdepth 1 -type d -name "20[01][0-9]*" | sort)
}

# Use mount_host.sh to mount the radar data partition and the data repository

get_folders /Volumes/anastasia-ril/data/moment /Volumes/Data/PX1000 tar.xz
