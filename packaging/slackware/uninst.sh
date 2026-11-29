#! /bin/sh

test ! -f /sbin/vera-inst || exit 0      # Upgrading

rm -f /sbin/vlad /sbin/vera
rm -f /usr/lib*/libvera.so
rm -f /usr/lib*/libpam_vera.so
rm -f /usr/lib*/security/pam_vera.so

oops=0

for f in /etc/rc.d/rc.sysvinit /etc/rc.d/rc.local /etc/rc.d/rc.local_shutdown \
			       /sbin/init /usr/sbin/logrotate
do
    if test -f ${f}.init
    then
	mv -f ${f}.init ${f}
	echo "Unhooked ${f} by force!"
	oops=1
    fi
done

rm -rf /etc/logrotate.conf.vera /etc/logrotate.d.vera

if test "$oops" = 1
then
    echo "Looks like you forgot to unhook, you're in trouble!"
    echo "Hopefully I just saved your bacon, but you MUST sync"
    echo "and do a hard power off!"
    echo ""
    echo "If you survive: rm -rf /lib/vera /etc/vera and /var/log/vera"
else
    rm -rf /lib/vera /etc/vera /var/log/vera
fi

pamdir=/etc/pam.d

for file in `ls $pamdir 2>/dev/null`
do
    case "$file" in
	*~)
	    continue
	    ;;
	*.*)
	    continue
	    ;;
	*)
	    if egrep -q '\bpam_vera\.so\b' "$pamdir/$file"
	    then
		echo "pam_vera.so still referenced in $pamdir/$file, this is harmless."
	    fi
    esac
done
