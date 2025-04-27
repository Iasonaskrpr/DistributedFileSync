#!/bin/bash

# Function to display usage instructions
usage() {
    echo "Usage: $0 -p <path> -c <command>"
    echo "Commands:"
    echo "  listAll      : List all directories with their last sync time and status"
    echo "  listMonitored: List directories that are actively monitored"
    echo "  listStopped  : List directories that are no longer monitored"
    echo "  purge        : Delete the target directory or logfile"
    exit 1
}


if [ $# -lt 4 ]; then
    usage
fi

while getopts "p:c:" opt; do
    if [ "$opt" = "p" ]; then
        path="$OPTARG"
    elif [ "$opt" = "c" ]; then
        command="$OPTARG"
    else
        usage
    fi
done

# Function to list all directories with last sync time and status
list_all() {
    if [[ ! -f "$path" ]]; then
        echo "Error: Log file not found at $path"
        return
    fi

    while IFS= read -r line; do
        if [[ "$line" =~ ^\[(.+)\][[:space:]]+\[([^]]+)\][[:space:]]+\[([^]]+)\].*\[(SUCCESS|PARTIAL|ERROR)\] ]]; then
            timestamp="${BASH_REMATCH[1]}"
            src="${BASH_REMATCH[2]}"
            tgt="${BASH_REMATCH[3]}"
            status="${BASH_REMATCH[4]}"
            echo "$src -> $tgt [Last Sync: $timestamp] [$status]"
        fi
    done < "$path"
}

# Function to list all monitored directories
list_monitored() {
    if [[ ! -f "$path" ]]; then
        echo "Error: Log file not found at $path"
        return
    fi

    while IFS= read -r line; do
        if [[ "$line" =~ ^\[([^\]]+)\][[:space:]]+Added[[:space:]]directory:[[:space:]]([^[:space:]]+)[[:space:]]*\-\>[[:space:]]*([^[:space:]]+) ]]; then
            timestamp="${BASH_REMATCH[1]}"
            src="${BASH_REMATCH[2]}"
            tgt="${BASH_REMATCH[3]}"
            echo "$src -> $tgt [Added at: $timestamp]"
        fi
    done < "$path"
}

list_stopped() {
    if [[ ! -f "$path" ]]; then
        echo "Error: Log file not found at $path"
        return
    fi

    while IFS= read -r line; do
        if [[ "$line" =~ ^\[(.+)\][[:space:]]+Monitoring\ stopped\ for:\ ([^[:space:]]+) ]]; then
            timestamp="${BASH_REMATCH[1]}"
            src="${BASH_REMATCH[2]}"
            echo "$src [Stopped at: $timestamp]"
        fi
    done < "$path"
}


# Function to purge a directory or log file
purge() {
    if [[ -d "$path" ]]; then
        echo "Purging backup directory:"
        echo "Deleting $path..."
        rm -rf "$path"
        echo "Purge complete."
    elif [[ -f "$path" ]]; then
        echo "Purging a log-file:"
        echo "Deleting $path..."
        rm -f "$path"
        echo "Purge complete."
    else
        echo "Error: $path not found."
    fi
}

if [ "$command" = "listAll" ]; then
    list_all
elif [ "$command" = "listMonitored" ]; then
    list_monitored
elif [ "$command" = "listStopped" ]; then
    list_stopped
elif [ "$command" = "purge" ]; then
    purge
else
    usage
fi
